// Integra los módulos del Examen Taller V y la consola UART con DMA.
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "adc_capture.h"
#include "app.h"
#include "cmd_parser.h"
#include "commands.h"
#include "heartbeat.h"
#include "i2c_bus.h"
#include "oled_sh1106.h"
#include "pwm.h"
#include "rtc_ds1307.h"
#include "system.h"

#define RX_BLOCK_SIZE  32U
#define TX_BUFFER_SIZE 2048U
#define LINE_MAX_LEN   63U
#define REPLY_SIZE     1536U
#define BUTTON_DEBOUNCE_MS 30U

typedef enum {
    PAGE_JOYSTICK = 0U,
    PAGE_DATE, // Nombra una opción de este enum.
    PAGE_CAPTURE, // Nombra una opción de este enum.
    PAGE_RGB, // Nombra una opción de este enum.
    PAGE_COLOR_WHEEL, // Nombra una opción de este enum.
    PAGE_COUNT // Nombra una opción de este enum.
} display_page_t;

typedef struct {
    uint8_t data[RX_BLOCK_SIZE];
    volatile uint16_t size;
    volatile bool ready;
} rx_block_t;

static UART_HandleTypeDef huart2;
static DMA_HandleTypeDef hdma_usart2_rx;
static DMA_HandleTypeDef hdma_usart2_tx;
static rx_block_t rx_block[2];
static volatile uint8_t rx_write_index = 0U;
static volatile bool rx_paused = false;
static volatile uint32_t rx_error_count = 0U;
static volatile uint32_t rx_last_error = 0U;
static uint8_t tx_fill[TX_BUFFER_SIZE];
static uint8_t tx_dma_buffer[TX_BUFFER_SIZE];
static uint16_t tx_fill_length = 0U;
static volatile bool tx_busy = false;
static char command_line[LINE_MAX_LEN + 1U];
static uint8_t command_length = 0U;
static bool command_too_long = false;
static uint8_t previous_byte = 0U;
static bool i2c_ready = false;
static bool rtc_ready = false;
static bool oled_ready = false;
static bool adc_ready = false;
static bool pwm_ready = false;
static bool fade_ready = false;
static uint16_t wheel_hue = 0U;
static uint32_t wheel_value = 0U;
static bool wheel_selection_valid = false;
static bool uart_ready = false;
static bool uart_dma_ready = false;
static uint32_t last_i2c_probe_ms = 0U;
static volatile bool button_irq_pending = false;
static display_page_t display_page = PAGE_JOYSTICK;
static bool button_pressed = false;
static bool button_release_timing = false;
static uint32_t button_edge_tick = 0U;

static bool uart2_init(void);
static void uart2_start_rx(void);
static bool uart2_send_bytes(const uint8_t *data, uint16_t length);
static bool uart2_send_text(const char *text);
static uint16_t uart2_tx_free(void);
static void uart2_flush(void);
static void line_add_byte(uint8_t new_byte);
static void line_execute(void);
static void adc_dump_service(void);
static bool joystick_to_rgb(uint16_t vrx, uint16_t vry, uint16_t *hue,
                            uint32_t *value, uint32_t *red,
                            uint32_t *green, uint32_t *blue);
static void dashboard_service(void);
static void joystick_button_service(void);

void app_init(void)
{
    uart_ready = uart2_init();
    i2c_ready = i2c_bus_init();
    if (i2c_ready) {
        rtc_ready = rtc_ds1307_init();
        oled_ready = oled_sh1106_init();
    }
    last_i2c_probe_ms = HAL_GetTick();
    adc_ready = adc_capture_init();
    if (adc_ready) {
        adc_ready = adc_capture_start_joystick();
    }
    pwm_ready = pwm_init();
    fade_ready = pwm_ready && pwm_start_fade();

    __HAL_RCC_GPIOA_CLK_ENABLE(); //Habilita el reloj de GPIOA para configurar PA0, conectado al botón del joystick.
    __HAL_RCC_SYSCFG_CLK_ENABLE(); //Habilita SYSCFG, que selecciona y enruta el pin GPIO hacia la línea EXTI.
    {
        GPIO_InitTypeDef button = {0}; //Crea en cero la estructura con los parámetros de configuración del botón.
        button.Pin = GPIO_PIN_0; //Selecciona PA0, conectado al pulsador del joystick.
        button.Mode = GPIO_MODE_IT_FALLING; //Genera EXTI en el flanco descendente cuando al presionar el botón la señal pasa de alto a bajo.
        button.Pull = GPIO_PULLUP; //Mantiene PA0 en alto cuando el pulsador está suelto.
        button.Speed = GPIO_SPEED_FREQ_LOW; //Deja la velocidad de salida en baja; no cambia la detección de esta entrada.
        HAL_GPIO_Init(GPIOA, &button); //Aplica en GPIOA la configuración descrita por la estructura button.
    }
    HAL_NVIC_SetPriority(EXTI0_IRQn, 4U, 0U); //Asigna a EXTI0 prioridad 4, de menor urgencia que las interrupciones configuradas con prioridad 2.
    HAL_NVIC_EnableIRQ(EXTI0_IRQn); //Habilita en el NVIC la interrupción externa EXTI0.

    if (uart_ready) {
        char startup_status[128];
        (void)uart2_send_text("\r\nTaller V STM32F411 ready. Type help.\r\n");
        (void)snprintf(startup_status, sizeof startup_status,
                       "init i2c=%s rtc=%s oled=%s adc=%s rgb=%s fade=%s\r\n> ",
                       i2c_ready ? "ok" : "fail",
                       rtc_ready ? "ok" : "checking",
                       oled_ready ? "ok" : "checking",
                       adc_ready ? "ok" : "fail",
                       pwm_ready ? "ok" : "fail",
                       fade_ready ? "ok" : "fail");
        (void)uart2_send_text(startup_status);
        uart2_start_rx();
    }
}

void app_loop(void)
{
    static uint32_t reported_errors = 0U;
    static bool capture_was_busy = false;
    uint8_t block_index;

    for (block_index = 0U; block_index < 2U; block_index++) {
        uint16_t byte_index;
        uint16_t block_size;
        bool block_ready;
        bool restart_rx;

        __disable_irq();
        block_ready = rx_block[block_index].ready;
        block_size = rx_block[block_index].size;
        __enable_irq();

        if (block_ready) {
            if (block_size > RX_BLOCK_SIZE) {
                block_size = RX_BLOCK_SIZE;
            }
            for (byte_index = 0U; byte_index < block_size; byte_index++) {
                line_add_byte(rx_block[block_index].data[byte_index]);
            }

            __disable_irq();
            rx_block[block_index].ready = false;
            restart_rx = rx_paused;
            if (restart_rx) {
                rx_paused = false;
                rx_write_index = block_index;
            }
            __enable_irq();
            if (restart_rx) {
                uart2_start_rx();
            }
        }
    }

    joystick_button_service();
    if (adc_capture_is_busy()) {
        display_page = PAGE_CAPTURE;
        capture_was_busy = true;
    } else if (capture_was_busy) {
        capture_was_busy = false;
    }
    adc_dump_service();
    if (adc_ready && adc_capture_is_ready() && !adc_capture_dump_active() &&
        !adc_capture_is_busy() && !adc_capture_is_joystick_mode()) {
        (void)adc_capture_start_joystick();
    }
    dashboard_service();
    if (rx_error_count != reported_errors) {
        char error_message[64];
        reported_errors = rx_error_count;
        (void)snprintf(error_message, sizeof error_message,
                       "\r\n[uart error 0x%02lX]\r\n",
                       (unsigned long)rx_last_error);
        (void)uart2_send_text(error_message);
    }
    uart2_flush();
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart2); // Solicita a HAL la operación indicada para el periférico.
}

void EXTI0_IRQHandler(void)
{
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0); // Configura o consulta el periférico GPIO mediante HAL.
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_0) {
        button_irq_pending = true;
        button_edge_tick = HAL_GetTick();
    }
}

void DMA1_Stream5_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart2_rx); // Solicita a HAL la operación indicada para el periférico.
}

void DMA1_Stream6_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart2_tx); // Solicita a HAL la operación indicada para el periférico.
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size)
{
    uint8_t completed_index;
    uint8_t next_index;

    if ((huart == NULL) || (huart->Instance != USART2) ||
        (HAL_UARTEx_GetRxEventType(huart) == HAL_UART_RXEVENT_HT)) {
        return;
    }
    completed_index = rx_write_index;
    rx_block[completed_index].size = size;
    rx_block[completed_index].ready = true;
    next_index = (uint8_t)(1U - completed_index);
    if (!rx_block[next_index].ready) {
        rx_write_index = next_index;
        uart2_start_rx();
    } else {
        rx_paused = true;
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if ((huart != NULL) && (huart->Instance == USART2)) {
        rx_last_error = HAL_UART_GetError(huart);
        rx_error_count++;
        if (huart->gState == HAL_UART_STATE_READY) {
            tx_busy = false;
        }
        if (!rx_paused) {
            uart2_start_rx();
        }
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if ((huart != NULL) && (huart->Instance == USART2)) {
        tx_busy = false;
    }
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio = {0};

    if ((huart == NULL) || (huart->Instance != USART2)) {
        return;
    }
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    uart_dma_ready = false;

    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio); // Configura o consulta el periférico GPIO mediante HAL.

    hdma_usart2_rx.Instance = DMA1_Stream5;
    hdma_usart2_rx.Init.Channel = DMA_CHANNEL_4;
    hdma_usart2_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart2_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_rx.Init.Mode = DMA_NORMAL;
    hdma_usart2_rx.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_usart2_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK) {
        return;
    }
    __HAL_LINKDMA(huart, hdmarx, hdma_usart2_rx);

    hdma_usart2_tx.Instance = DMA1_Stream6;
    hdma_usart2_tx.Init.Channel = DMA_CHANNEL_4;
    hdma_usart2_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart2_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_tx.Init.Mode = DMA_NORMAL;
    hdma_usart2_tx.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_usart2_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_tx) != HAL_OK) {
        return;
    }
    __HAL_LINKDMA(huart, hdmatx, hdma_usart2_tx);
    uart_dma_ready = true;

    HAL_NVIC_SetPriority(USART2_IRQn, 2U, 0U); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_EnableIRQ(USART2_IRQn); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 2U, 0U); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 2U, 0U); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn); // Configura o habilita una interrupción mediante HAL y NVIC.
}

static bool uart2_init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200U;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if ((HAL_UART_Init(&huart2) != HAL_OK) || !uart_dma_ready) {
        return false;
    }
    return true;
}

static void uart2_start_rx(void)
{
    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart2,
                                     rx_block[rx_write_index].data,
                                     RX_BLOCK_SIZE) != HAL_OK) {
        rx_last_error = HAL_UART_GetError(&huart2);
        rx_error_count++;
    }
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
}

static uint16_t uart2_tx_free(void)
{
    return (uint16_t)(TX_BUFFER_SIZE - tx_fill_length);
}

static bool uart2_send_bytes(const uint8_t *data, uint16_t length)
{
    if ((data == NULL) || (length == 0U)) {
        return false;
    }
    if (length > uart2_tx_free()) {
        return false;
    }
    memcpy(&tx_fill[tx_fill_length], data, length); // Copia la cantidad de bytes indicada entre buffers.
    tx_fill_length = (uint16_t)(tx_fill_length + length);
    return true;
}

static bool uart2_send_text(const char *text)
{
    size_t length;
    if (text == NULL) {
        return false;
    }
    length = strlen(text);
    if (length > UINT16_MAX) {
        return false;
    }
    return uart2_send_bytes((const uint8_t *)text, (uint16_t)length);
}

static void uart2_flush(void)
{
    uint16_t dma_length;
    HAL_StatusTypeDef status;

    __disable_irq();
    if (tx_busy || (tx_fill_length == 0U)) {
        __enable_irq();
        return;
    }
    tx_busy = true;
    dma_length = tx_fill_length;
    memcpy(tx_dma_buffer, tx_fill, dma_length); // Copia la cantidad de bytes indicada entre buffers.
    tx_fill_length = 0U;
    status = HAL_UART_Transmit_DMA(&huart2, tx_dma_buffer, dma_length);
    if (status != HAL_OK) {
        tx_busy = false;
        memcpy(tx_fill, tx_dma_buffer, dma_length); // Copia la cantidad de bytes indicada entre buffers.
        tx_fill_length = dma_length;
    }
    __enable_irq();
}

static void line_add_byte(uint8_t new_byte)
{
    if ((new_byte == '\n') && (previous_byte == '\r')) {
        previous_byte = new_byte;
        return;
    }
    if ((new_byte == '\r') || (new_byte == '\n')) {
        (void)uart2_send_text("\r\n");
        line_execute();
        (void)uart2_send_text("> ");
        previous_byte = new_byte;
        return;
    }

    previous_byte = new_byte;
    (void)uart2_send_bytes(&new_byte, 1U);
    if (!command_too_long) {
        if (command_length < LINE_MAX_LEN) {
            command_line[command_length] = (char)new_byte;
            command_length++;
        } else {
            command_too_long = true;
        }
    }
}

static void line_execute(void)
{
    cmd_t command;
    char reply[REPLY_SIZE];

    if (command_too_long) {
        (void)uart2_send_text("error: line too long\r\n");
    } else if (command_length > 0U) {
        command_line[command_length] = '\0';
        if (cmd_parse(command_line, &command)) {
            commands_execute(&command, reply, sizeof reply); // Valida y ejecuta el comando ya interpretado.
            (void)uart2_send_text(reply);
            (void)uart2_send_text("\r\n");
        }
    }
    command_length = 0U;
    command_too_long = false;
}

static void adc_dump_service(void)
{
    char output_line[32];

    while (adc_capture_dump_active() && (uart2_tx_free() >= sizeof output_line)) {
        if (!adc_capture_dump_next(output_line, sizeof output_line)) {
            break;
        }
        (void)uart2_send_text(output_line);
    }
}

static bool joystick_to_rgb(uint16_t vrx, uint16_t vry, uint16_t *hue_out,
                            uint32_t *value_out, uint32_t *red,
                            uint32_t *green, uint32_t *blue)
{
    int32_t x = (int32_t)vry - 2048;
    int32_t y = (int32_t)vrx - 2048;
    uint32_t abs_x = (uint32_t)((x < 0) ? -x : x);
    uint32_t abs_y = (uint32_t)((y < 0) ? -y : y);
    uint32_t major = (abs_x > abs_y) ? abs_x : abs_y;
    uint32_t minor = (abs_x > abs_y) ? abs_y : abs_x;
    uint32_t radius = major + ((minor * 414U) / 1000U);
    uint32_t value = (major * 100U) / 2047U;
    uint32_t base_angle;
    uint32_t hue;
    uint32_t fraction;
    uint32_t q;
    uint32_t t;

    if ((radius <= 64U) || (major == 0U)) {
        return false;
    }
    if (abs_x >= abs_y) {
        base_angle = (45U * abs_y) / abs_x;
    } else {
        base_angle = 90U - ((45U * abs_x) / abs_y);
    }
    if ((x >= 0) && (y >= 0)) {
        hue = base_angle;
    } else if ((x < 0) && (y >= 0)) {
        hue = 180U - base_angle;
    } else if ((x < 0) && (y < 0)) {
        hue = 180U + base_angle;
    } else {
        hue = 360U - base_angle;
    }
    if (hue >= 360U) {
        hue = 0U;
    }
    if (value > 100U) {
        value = 100U;
    }

    fraction = ((hue % 60U) * 100U) / 60U;
    q = (value * (100U - fraction)) / 100U;
    t = (value * fraction) / 100U;
    switch (hue / 60U) { // Selecciona la rama que corresponda al valor indicado.
    case 0U: *red = value; *green = t; *blue = 0U; break;
    case 1U: *red = q; *green = value; *blue = 0U; break;
    case 2U: *red = 0U; *green = value; *blue = t; break;
    case 3U: *red = 0U; *green = q; *blue = value; break;
    case 4U: *red = t; *green = 0U; *blue = value; break;
    default: *red = value; *green = 0U; *blue = q; break;
    }
    *hue_out = (uint16_t)hue;
    *value_out = value;
    return true;
}

static void dashboard_service(void)
{
    static uint32_t last_update_ms = 0U;
    static bool rtc_status_reported = false;
    static bool oled_status_reported = false;
    rtc_datetime_t datetime = {0};
    uint16_t vrx = 2048U;
    uint16_t vry = 2048U;
    uint32_t red = 0U;
    uint32_t green = 0U;
    uint32_t blue = 0U;
    uint32_t x_delta = 0U;
    uint32_t y_delta = 0U;
    uint32_t rgb_value = 0U;
    uint16_t rgb_hue = 0U;
    uint8_t display_hour;
    const char *meridiem;
    bool joystick_sample_ready = false;
    char line[5][17];
    uint32_t now = HAL_GetTick();
    uint8_t index;

    rgb_hue = wheel_hue;
    rgb_value = wheel_value;

    if ((now - last_update_ms) < 200U) {
        return;
    }
    last_update_ms = now;

    if ((!i2c_ready || !rtc_ready || !oled_ready) &&
        ((now - last_i2c_probe_ms) >= 1000U)) {
        last_i2c_probe_ms = now;
        if (!i2c_ready) {
            i2c_ready = i2c_bus_recover();
        }
        if (i2c_ready && !rtc_ready) {
            rtc_ready = rtc_ds1307_init();
        }
        if (i2c_ready && !oled_ready) {
            oled_ready = oled_sh1106_init();
        }
    }
    if (rtc_ready && !rtc_status_reported) {
        if (uart_ready) {
            (void)uart2_send_text("\r\n[device status] RTC DS1307 ready\r\n");
        }
        rtc_status_reported = true;
    } else if (!rtc_ready) {
        rtc_status_reported = false;
    }
    if (oled_ready && !oled_status_reported) {
        if (uart_ready) {
            (void)uart2_send_text("\r\n[device status] OLED ready\r\n");
        }
        oled_status_reported = true;
    } else if (!oled_ready) {
        oled_status_reported = false;
    }

    if (rtc_ready && rtc_ds1307_read(&datetime)) {
        //La OLED presenta la hora en formato de 12 horas; el RTC y la UART conservan el formato de 24 horas.
        display_hour = (uint8_t)(datetime.hour % 12U); //Convierte 0–23 al rango de 0–11.
        if (display_hour == 0U) { //En un reloj de 12 horas, la medianoche y el mediodía se muestran como 12.
            display_hour = 12U; //Reemplaza la hora cero por 12 para mostrar 12 AM o 12 PM.
        }
        meridiem = (datetime.hour >= 12U) ? "PM" : "AM"; //Identifica si la hora corresponde a la mañana o a la tarde/noche.
        (void)snprintf(line[1], sizeof line[1], "%02u/%02u/%02u",
                       (unsigned int)(datetime.year % 100U),
                       (unsigned int)datetime.month, (unsigned int)datetime.day);
        (void)snprintf(line[0], sizeof line[0], "%02u:%02u:%02u %s",
                       (unsigned int)display_hour, (unsigned int)datetime.minute,
                       (unsigned int)datetime.second, meridiem);
    } else {
        if (rtc_ready && !rtc_ds1307_init()) {
            rtc_ready = false;
            i2c_ready = i2c_bus_recover();
            last_i2c_probe_ms = now;
        }
        (void)snprintf(line[0], sizeof line[0], "RTC NO DATA");
        (void)snprintf(line[1], sizeof line[1], "RTC_GET/SET");
    }
    (void)snprintf(line[1], sizeof line[1], "%s",
                   (display_page == PAGE_JOYSTICK) ? "JOYS" :
                   (display_page == PAGE_DATE) ? "DATE" :
                   (display_page == PAGE_CAPTURE) ? "CAPT" :
                   (display_page == PAGE_RGB) ? "RGB" : "WHEL");
    if (adc_ready && adc_capture_get_latest(&vrx, &vry)) {
        joystick_sample_ready = true;
        (void)snprintf(line[2], sizeof line[2], "X:%04u Y:%04u",
                       (unsigned int)vrx, (unsigned int)vry);
        // La orientación de la placa intercambia los ejes del joystick en pantalla.
        x_delta = (vry > 2048U) ? (uint32_t)(vry - 2048U) : (uint32_t)(2048U - vry);
        y_delta = (vrx > 2048U) ? (uint32_t)(vrx - 2048U) : (uint32_t)(2048U - vrx);
    } else if (adc_ready && adc_capture_is_busy()) {
        (void)snprintf(line[2], sizeof line[2], "ADC CAPTURING");
    } else {
        (void)snprintf(line[2], sizeof line[2], "ADC WAIT");
    }
    if ((display_page == PAGE_COLOR_WHEEL) && pwm_ready && joystick_sample_ready) {
        if (joystick_to_rgb(vrx, vry, &rgb_hue, &rgb_value,
                            &red, &green, &blue) &&
            pwm_set_rgb_static(red, green, blue)) {
            wheel_hue = rgb_hue;
            wheel_value = rgb_value;
            wheel_selection_valid = true;
        }
    }
    if (pwm_ready) {
        pwm_get_rgb(&red, &green, &blue);
        (void)snprintf(line[3], sizeof line[3], "R%02lu G%02lu B%02lu",
                       (unsigned long)red, (unsigned long)green,
                       (unsigned long)blue);
    } else {
        (void)snprintf(line[3], sizeof line[3], "RGB OFFLINE");
    }
    if (display_page == PAGE_DATE) {
        (void)snprintf(line[2], sizeof line[2], "D:%02u M:%02u",
                       (unsigned int)datetime.day, (unsigned int)datetime.month);
        (void)snprintf(line[3], sizeof line[3], "YEAR: %04u",
                       (unsigned int)datetime.year);
        line[4][0] = '\0';
    } else if (display_page == PAGE_CAPTURE) {
        (void)snprintf(line[2], sizeof line[2], "FS:%lu N:512",
                       (unsigned long)adc_capture_get_rate());
        (void)snprintf(line[3], sizeof line[3], "CH:4,1 %s",
                       adc_capture_is_busy() ? "BUSY" :
                       (adc_capture_is_ready() ? "READY" : "IDLE"));
        line[4][0] = '\0';
    } else if (display_page == PAGE_JOYSTICK) {
        (void)snprintf(line[3], sizeof line[3], "JOYSTICK AXES");
        line[4][0] = '\0';
    } else if (display_page == PAGE_COLOR_WHEEL) {
        (void)snprintf(line[2], sizeof line[2], "R:%03lu", (unsigned long)red);
        (void)snprintf(line[3], sizeof line[3], "G:%03lu", (unsigned long)green);
        (void)snprintf(line[4], sizeof line[4], "B:%03lu", (unsigned long)blue);
    } else {
        (void)snprintf(line[2], sizeof line[2], "R%lu G%lu B%lu",
                       (unsigned long)red, (unsigned long)green,
                       (unsigned long)blue);
        (void)snprintf(line[3], sizeof line[3], "PERIOD %lu MS",
                       (unsigned long)pwm_get_fade_period());
        (void)snprintf(line[4], sizeof line[4], "%s",
                       pwm_fade_has_error() ? "DMA ERROR" :
                       (pwm_is_enabled() ?
                        (pwm_is_fade_mode() ? "ON BREATH" : "ON STATIC") :
                        (pwm_is_fade_mode() ? "OFF BREATH" : "OFF STATIC")));
    }

    if (!oled_ready) {
        return;
    }
    oled_sh1106_clear();
    oled_sh1106_write_text(0U, 1U, line[0]);
    oled_sh1106_write_text(88U, 1U, line[1]);
    for (index = 0U; index < 128U; index++) {
        oled_sh1106_draw_pixel(index, 13U);
    }
    if (display_page == PAGE_JOYSTICK) {
        char value_line[17];
        uint32_t point_x = 73U + (((uint32_t)vry * 49U) / 4095U);
        uint32_t point_y = 20U + (((uint32_t)(4095U - vrx) * 37U) / 4095U);

        (void)snprintf(value_line, sizeof value_line, "X:%04u", (unsigned int)vry);
        oled_sh1106_write_text(0U, 16U, value_line);
        (void)snprintf(value_line, sizeof value_line, "Y:%04u", (unsigned int)vrx);
        oled_sh1106_write_text(0U, 28U, value_line);
        oled_sh1106_write_text(0U, 40U, "X");
        oled_sh1106_write_text(0U, 52U, "Y");
        oled_sh1106_draw_rect(12U, 43U, 54U, 7U);
        oled_sh1106_draw_rect(12U, 55U, 54U, 7U);
        oled_sh1106_fill_rect(14U, 45U, (x_delta * 48U) / 2047U, 3U);
        oled_sh1106_fill_rect(14U, 57U, (y_delta * 48U) / 2047U, 3U);
        oled_sh1106_draw_rect(70U, 17U, 56U, 44U);
        oled_sh1106_fill_rect(point_x - 1U, point_y - 1U, 3U, 3U);
    } else if (display_page == PAGE_COLOR_WHEEL) {
        char value_line[17];
        int32_t joystick_x = (int32_t)vry - 2048;
        int32_t joystick_y = (int32_t)vrx - 2048;
        uint32_t abs_x = (uint32_t)((joystick_x < 0) ? -joystick_x : joystick_x);
        uint32_t abs_y = (uint32_t)((joystick_y < 0) ? -joystick_y : joystick_y);
        uint32_t major = (abs_x > abs_y) ? abs_x : abs_y;
        uint32_t minor = (abs_x > abs_y) ? abs_y : abs_x;
        uint32_t radius = major + ((minor * 414U) / 1000U);
        int32_t point_x = 106;
        int32_t point_y = 38;

        if (radius > 64U) {
            point_x += (joystick_x * 16) / (int32_t)radius;
            point_y -= (joystick_y * 16) / (int32_t)radius;
        }

        oled_sh1106_write_text(0U, 16U, line[2]);
        oled_sh1106_write_text(0U, 28U, line[3]);
        oled_sh1106_write_text(0U, 40U, line[4]);
        if (wheel_selection_valid) {
            (void)snprintf(value_line, sizeof value_line, "H%03u V%03lu",
                           (unsigned int)rgb_hue, (unsigned long)rgb_value);
        } else {
            (void)snprintf(value_line, sizeof value_line, "MOVE STICK");
        }
        oled_sh1106_write_text(0U, 52U, value_line);
        oled_sh1106_draw_circle(106U, 38U, 18U);
        oled_sh1106_fill_rect((unsigned int)(point_x - 1),
                              (unsigned int)(point_y - 1), 3U, 3U);
    } else {
        oled_sh1106_write_text(0U, 21U, line[2]);
        oled_sh1106_write_text(0U, 34U, line[3]);
        oled_sh1106_write_text(0U, 47U, line[4]);
    }
    if (!oled_sh1106_refresh()) {
        oled_ready = false;
        i2c_ready = i2c_bus_recover();
        last_i2c_probe_ms = now;
    }
}

static void joystick_button_service(void)
{
    uint32_t now = HAL_GetTick();
    bool edge_seen;

    __disable_irq(); //Entra a una sección crítica para leer y limpiar la bandera de forma consistente.
    edge_seen = button_irq_pending; //Guarda localmente si la ISR registró una nueva pulsación.
    button_irq_pending = false; //Limpia la bandera para que pueda señalar el siguiente flanco.
    __enable_irq(); //Termina la sección crítica y permite atender nuevas interrupciones.

    if (edge_seen && !button_pressed) {
        button_edge_tick = now;
    }
    if (!button_pressed && ((now - button_edge_tick) >= BUTTON_DEBOUNCE_MS) &&
        (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET)) {
        button_pressed = true;
        button_release_timing = false;
        display_page = (display_page_t)((display_page + 1U) % PAGE_COUNT);
    }
    if (button_pressed && (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET)) {
        if (!button_release_timing) {
            button_release_timing = true;
            button_edge_tick = now;
        } else if ((now - button_edge_tick) >= BUTTON_DEBOUNCE_MS) {
            button_pressed = false;
            button_release_timing = false;
        }
    } else if (button_pressed) {
        button_release_timing = false;
    }
}
