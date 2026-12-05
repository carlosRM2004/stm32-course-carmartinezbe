/* Core/app_2_interrupt/app.c — Etapa 2: recepción por interrupción */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "cmd_parser.h"
#include "commands.h"
#include "system.h"

#define TX_TIMEOUT_MS  100U
#define RX_RING_SIZE   64U      /* debe ser potencia de dos */
#define LINE_MAX_LEN   63U
#define REPLY_SIZE     96U

static UART_HandleTypeDef huart2;
static uint8_t rx_byte;                        /* el HAL guarda aquí cada byte recibido */
static uint8_t rx_ring[RX_RING_SIZE];
static volatile uint16_t rx_head = 0U;         /* escrito solo por la interrupción */
static volatile uint16_t rx_tail = 0U;         /* escrito solo por app_loop() */
static volatile uint32_t rx_error_count = 0U;
static volatile uint32_t rx_last_error = 0U;
static char line[LINE_MAX_LEN + 1U];
static uint8_t line_len = 0U;
static bool line_too_long = false;
static uint8_t previous_byte = 0U;

static void uart2_init(void);
static void uart2_start_rx(void);
static void uart2_send_text(const char *text);
static void uart2_send_byte(uint8_t byte_to_send);
static void rx_ring_put(uint8_t byte_to_put);
static bool rx_ring_get(uint8_t *byte_to_get);
static void line_add_byte(uint8_t new_byte);
static void line_execute(void);

/* Se ejecuta una vez al arrancar, después del reloj y el heartbeat.
   Configura USART2, imprime el banner e inicia la primera recepción. */
void app_init(void)
{
    uart2_init();
    uart2_send_text("\r\nStage 2: interrupt reception.\r\n> ");
    uart2_start_rx();
}

/* Se ejecuta para siempre, llamada desde main(). Saca cada byte que la
   interrupción guardó en el anillo y lo imprime; luego reporta cualquier
   error de recepción. */
void app_loop(void)
{
    static uint32_t reported_errors = 0U;
    uint8_t byte_aux;
    char msg[64];

    /* 1. Vaciar el anillo: cada byte que capturó la interrupción */
    while (rx_ring_get(&byte_aux)) {
        line_add_byte(byte_aux);
    }

    /* 2. Reportar los errores de recepción vistos por la interrupción */
    if (rx_error_count != reported_errors) {
        reported_errors = rx_error_count;
        (void)snprintf(msg, sizeof msg, "\r\n[uart error 0x%02lX, reception restarted]\r\n",
                       (unsigned long)rx_last_error);
        uart2_send_text(msg);
    }
}

/* ---- Lado de la interrupción -------------------------------------------- */

/* Manejador de interrupción de USART2: su nombre debe coincidir con la
   tabla de vectores. Solo le pasa el evento al HAL, que averigua qué pasó. */
void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart2);
}

/* Llamada por el HAL, dentro de la interrupción, cuando llegó el byte pedido.
   Escribimos nuestra propia versión porque el HAL define esta función como
   __weak (un marcador vacío), así que el enlazador usa la nuestra.
   Guarda el byte en el anillo y pide el siguiente. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        rx_ring_put(rx_byte);
        uart2_start_rx();            /* pedirle al HAL el siguiente byte */
    }
}

/* Llamada por el HAL, dentro de la interrupción, cuando USART2 reporta un error.
   Escribimos nuestra propia versión porque el HAL define esta función como
   __weak (un marcador vacío), así que el enlazador usa la nuestra.
   Registra el error y reinicia la recepción. */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        rx_last_error = HAL_UART_GetError(huart);
        rx_error_count++;
        uart2_start_rx();            /* un overrun detiene la recepción: iniciarla de nuevo */
    }
}

/* ---- Funciones privadas ------------------------------------------------- */

/* Configura USART2 a 115200 8N1 en PA2/PA3 y le permite interrumpir a la CPU.
   Los pasos 1 a 3 son los mismos que en la Etapa 1; el paso 4 es nuevo. */
static void uart2_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance          = USART2;
    huart2.Init.BaudRate     = 115200U;
    huart2.Init.WordLength   = UART_WORDLENGTH_8B;
    huart2.Init.StopBits     = UART_STOPBITS_1;
    huart2.Init.Parity       = UART_PARITY_NONE;
    huart2.Init.Mode         = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }

    /* 4. NVIC: aceptar las peticiones de USART2, con prioridad por encima de la del heartbeat */
    HAL_NVIC_SetPriority(USART2_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
}

/* Le pide al HAL recibir un byte por interrupción en rx_byte.
   Retorna de inmediato; el byte llega después, a través de HAL_UART_RxCpltCallback(). */
static void uart2_start_rx(void)
{
    /* HAL_BUSY es normal tras un error de trama o de ruido: la recepción sigue en marcha */
    (void)HAL_UART_Receive_IT(&huart2, &rx_byte, 1U);
}

/* Envía una cadena C y espera hasta que haya salido (bloqueante, como en la Etapa 1). */
static void uart2_send_text(const char *text)
{
    (void)HAL_UART_Transmit(&huart2, (const uint8_t *)text,
                            (uint16_t)strlen(text), TX_TIMEOUT_MS);
}

/* Envía un byte sin tratarlo como una cadena terminada en cero. */
static void uart2_send_byte(uint8_t byte_to_send)
{
    (void)HAL_UART_Transmit(&huart2, &byte_to_send, 1U, TX_TIMEOUT_MS);
}

/* Hace eco de los caracteres, reconoce Enter y añade los bytes a la línea. */
static void line_add_byte(uint8_t new_byte)
{
    if ((new_byte == '\n') && (previous_byte == '\r')) {
        previous_byte = new_byte;
        return;
    }

    if ((new_byte == '\r') || (new_byte == '\n')) {
        uart2_send_text("\r\n");
        line_execute();
        uart2_send_text("> ");
        previous_byte = new_byte;
        return;
    }

    previous_byte = new_byte;
    uart2_send_byte(new_byte);

    if (!line_too_long) {
        if (line_len < LINE_MAX_LEN) {
            line[line_len] = (char)new_byte;
            line_len++;
        } else {
            line_too_long = true;
        }
    }
}

/* Termina y ejecuta la línea; siempre deja el buffer listo para la siguiente. */
static void line_execute(void)
{
    cmd_t cmd;
    char reply[REPLY_SIZE];

    if (line_too_long) {
        uart2_send_text("error: line too long\r\n");
    } else if (line_len > 0U) {
        line[line_len] = '\0';
        if (cmd_parse(line, &cmd)) {
            commands_execute(&cmd, reply, sizeof reply);
            uart2_send_text(reply);
            uart2_send_text("\r\n");
        }
    }

    line_len = 0U;
    line_too_long = false;
}

/* Buffer circular, lado productor: llamada solo desde la interrupción.
   Guarda byte_to_put en rx_head. Si el anillo está lleno, el byte se descarta. */
static void rx_ring_put(uint8_t byte_to_put)
{
    uint16_t next = (uint16_t)((rx_head + 1U) & (RX_RING_SIZE - 1U));

    if (next != rx_tail) {
        rx_ring[rx_head] = byte_to_put;
        rx_head = next;
    }
}

/* Buffer circular, lado consumidor: llamada solo desde app_loop().
   Copia el byte más antiguo en *byte_to_get. Retorna false si el anillo está vacío. */
static bool rx_ring_get(uint8_t *byte_to_get)
{
    if (rx_tail == rx_head) {
        return false;
    }
    *byte_to_get = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1U) & (RX_RING_SIZE - 1U));
    return true;
}
