/* Core/app_3_dma_idle/app.c — Stage 3: UART reception with DMA and IDLE */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "system.h"

#define RX_DMA_SIZE 32U
#define TX_TIMEOUT_MS 100U

static UART_HandleTypeDef huart2;
static DMA_HandleTypeDef hdma_usart2_rx;
static uint8_t rx_dma_buf[RX_DMA_SIZE];
static volatile uint16_t rx_event_size = 0U;
static volatile HAL_UART_RxEventTypeTypeDef rx_event_type = HAL_UART_RXEVENT_IDLE;
static volatile bool rx_event_ready = false;
static volatile uint32_t rx_error_count = 0U;
static volatile uint32_t rx_last_error = 0U;

static void uart2_init(void);
static void uart2_start_rx(void);
static void uart2_send_text(const char *text);
static void print_block(HAL_UART_RxEventTypeTypeDef event_type, uint16_t size);
static void event_name(HAL_UART_RxEventTypeTypeDef event_type, char *name, size_t name_size);

void app_init(void)
{
    uart2_init();
    uart2_send_text("\r\nStage 3: DMA + IDLE. Type or paste text.\r\n");
    uart2_start_rx();
}

void app_loop(void)
{
    static uint32_t reported_errors = 0U;
    uint16_t size_aux = 0U;
    HAL_UART_RxEventTypeTypeDef type_aux = HAL_UART_RXEVENT_IDLE;
    bool event_ready_aux = false;
    char msg[80];

    __disable_irq();
    if (rx_event_ready) {
        size_aux = rx_event_size;
        type_aux = rx_event_type;
        rx_event_ready = false;
        event_ready_aux = true;
    }
    __enable_irq();

    if (event_ready_aux) {
        print_block(type_aux, size_aux);
    }

    if (rx_error_count != reported_errors) {
        reported_errors = rx_error_count;
        (void)snprintf(msg, sizeof msg,
                       "[uart error 0x%02lX, reception restarted]\r\n",
                       (unsigned long)rx_last_error);
        uart2_send_text(msg);
    }
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart2);
}

void DMA1_Stream5_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size)
{
    if (huart->Instance == USART2) {
        rx_event_size = size;
        rx_event_type = HAL_UARTEx_GetRxEventType(huart);
        rx_event_ready = true;
        uart2_start_rx();
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        rx_last_error = HAL_UART_GetError(huart);
        rx_error_count++;
        uart2_start_rx();
    }
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio = {0};

    if (huart->Instance != USART2) {
        return;
    }

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    hdma_usart2_rx.Instance                 = DMA1_Stream5;
    hdma_usart2_rx.Init.Channel              = DMA_CHANNEL_4;
    hdma_usart2_rx.Init.Direction            = DMA_PERIPH_TO_MEMORY;
    hdma_usart2_rx.Init.PeriphInc            = DMA_PINC_DISABLE;
    hdma_usart2_rx.Init.MemInc               = DMA_MINC_ENABLE;
    hdma_usart2_rx.Init.PeriphDataAlignment  = DMA_PDATAALIGN_BYTE;
    hdma_usart2_rx.Init.MemDataAlignment     = DMA_MDATAALIGN_BYTE;
    hdma_usart2_rx.Init.Mode                 = DMA_NORMAL;
    hdma_usart2_rx.Init.Priority             = DMA_PRIORITY_HIGH;
    hdma_usart2_rx.Init.FIFOMode             = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK) {
        Error_Handler();
    }
    __HAL_LINKDMA(huart, hdmarx, hdma_usart2_rx);

    HAL_NVIC_SetPriority(USART2_IRQn, 2U, 0U);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 2U, 0U);
    HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
}

static void uart2_init(void)
{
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
}

static void uart2_start_rx(void)
{
    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_dma_buf, RX_DMA_SIZE) != HAL_OK) {
        Error_Handler();
    }
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
}

static void uart2_send_text(const char *text)
{
    (void)HAL_UART_Transmit(&huart2, (const uint8_t *)text,
                            (uint16_t)strlen(text), TX_TIMEOUT_MS);
}

static void print_block(HAL_UART_RxEventTypeTypeDef type, uint16_t size)
{
    char name[8];
    char data[RX_DMA_SIZE + 1U];
    char msg[80];
    uint16_t index;

    if (size > RX_DMA_SIZE) {
        size = RX_DMA_SIZE;
    }
    event_name(type, name, sizeof name);
    for (index = 0U; index < size; index++) {
        uint8_t byte = rx_dma_buf[index];
        data[index] = ((byte >= 0x20U) && (byte < 0x7FU)) ? (char)byte : '.';
    }
    data[size] = '\0';
    (void)snprintf(msg, sizeof msg, "[%s %2u bytes] '%s'\r\n",
                   name, (unsigned int)size, data);
    uart2_send_text(msg);
}

static void event_name(HAL_UART_RxEventTypeTypeDef type, char *name, size_t name_size)
{
    const char *event_text = "UNKNOWN";

    if (type == HAL_UART_RXEVENT_IDLE) {
        event_text = "IDLE";
    } else if (type == HAL_UART_RXEVENT_TC) {
        event_text = "TC";
    } else if (type == HAL_UART_RXEVENT_HT) {
        event_text = "HT";
    }
    (void)snprintf(name, name_size, "%s", event_text);
}
