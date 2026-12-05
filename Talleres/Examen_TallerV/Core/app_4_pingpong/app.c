/* Core/app_4_pingpong/app.c — Stage 4: ping-pong RX, DMA TX and commands */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "cmd_parser.h"
#include "commands.h"
#include "pwm.h"
#include "system.h"

#define RX_BLOCK_SIZE 32U
#define TX_BUFFER_SIZE 256U
#define LINE_MAX_LEN 63U
#define REPLY_SIZE 96U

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
static volatile uint32_t rx_pause_count = 0U;
static volatile uint32_t rx_error_count = 0U;
static volatile uint32_t rx_last_error = 0U;
static uint8_t tx_fill[TX_BUFFER_SIZE];
static uint8_t tx_dma_buf[TX_BUFFER_SIZE];
static uint16_t tx_fill_len = 0U;
static volatile bool tx_busy = false;
static char line[LINE_MAX_LEN + 1U];
static uint8_t line_len = 0U;
static bool line_too_long = false;
static uint8_t previous_byte = 0U;

static void uart2_init(void);
static void uart2_start_rx(void);
static void uart2_send_text(const char *text);
static void uart2_send_bytes(const uint8_t *data, uint16_t length);
static void uart2_flush(void);
static void line_add_byte(uint8_t new_byte);
static void line_execute(void);

void app_init(void)
{
    uart2_init();
    pwm_init();
    uart2_send_text("\r\nStage 4: ping-pong reception.\r\n> ");
    uart2_start_rx();
}

void app_loop(void)
{
    static uint32_t reported_errors = 0U;
    static uint32_t reported_pauses = 0U;
    uint8_t block_index;
    char msg[88];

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

    if (rx_pause_count != reported_pauses) {
        reported_pauses = rx_pause_count;
        uart2_send_text("[reception paused: both blocks busy, data lost]\r\n");
    }

    if (rx_error_count != reported_errors) {
        reported_errors = rx_error_count;
        (void)snprintf(msg, sizeof msg,
                       "[uart error 0x%02lX, reception restarted]\r\n",
                       (unsigned long)rx_last_error);
        uart2_send_text(msg);
    }

    uart2_flush();
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart2);
}

void DMA1_Stream5_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
}

void DMA1_Stream6_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart2_tx);
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size)
{
    uint8_t completed_index;
    uint8_t next_index;

    if (huart->Instance != USART2) {
        return;
    }
    if (HAL_UARTEx_GetRxEventType(huart) == HAL_UART_RXEVENT_HT) {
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
        rx_pause_count++;
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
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
    if (huart->Instance == USART2) {
        tx_busy = false;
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

    hdma_usart2_tx.Instance                 = DMA1_Stream6;
    hdma_usart2_tx.Init.Channel              = DMA_CHANNEL_4;
    hdma_usart2_tx.Init.Direction            = DMA_MEMORY_TO_PERIPH;
    hdma_usart2_tx.Init.PeriphInc            = DMA_PINC_DISABLE;
    hdma_usart2_tx.Init.MemInc               = DMA_MINC_ENABLE;
    hdma_usart2_tx.Init.PeriphDataAlignment  = DMA_PDATAALIGN_BYTE;
    hdma_usart2_tx.Init.MemDataAlignment     = DMA_MDATAALIGN_BYTE;
    hdma_usart2_tx.Init.Mode                 = DMA_NORMAL;
    hdma_usart2_tx.Init.Priority             = DMA_PRIORITY_HIGH;
    hdma_usart2_tx.Init.FIFOMode             = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_tx) != HAL_OK) {
        Error_Handler();
    }
    __HAL_LINKDMA(huart, hdmatx, hdma_usart2_tx);

    HAL_NVIC_SetPriority(USART2_IRQn, 2U, 0U);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 2U, 0U);
    HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
    HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 2U, 0U);
    HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);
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
    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart2,
                                     rx_block[rx_write_index].data,
                                     RX_BLOCK_SIZE) != HAL_OK) {
        Error_Handler();
    }
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
}

static void uart2_send_text(const char *text)
{
    uart2_send_bytes((const uint8_t *)text, (uint16_t)strlen(text));
}

static void uart2_send_bytes(const uint8_t *data, uint16_t length)
{
    uint16_t available;
    uint16_t copy_length;

    if ((data == NULL) || (length == 0U)) {
        return;
    }
    available = (uint16_t)(TX_BUFFER_SIZE - tx_fill_len);
    copy_length = (length < available) ? length : available;
    if (copy_length > 0U) {
        memcpy(&tx_fill[tx_fill_len], data, copy_length);
        tx_fill_len = (uint16_t)(tx_fill_len + copy_length);
    }
}

static void uart2_flush(void)
{
    uint16_t dma_length;
    HAL_StatusTypeDef status;

    __disable_irq();
    if (tx_busy || (tx_fill_len == 0U)) {
        __enable_irq();
        return;
    }
    tx_busy = true;
    dma_length = tx_fill_len;
    memcpy(tx_dma_buf, tx_fill, dma_length);
    tx_fill_len = 0U;
    status = HAL_UART_Transmit_DMA(&huart2, tx_dma_buf, dma_length);
    if (status != HAL_OK) {
        tx_busy = false;
        if ((uint32_t)tx_fill_len + dma_length <= TX_BUFFER_SIZE) {
            memmove(&tx_fill[dma_length], tx_fill, tx_fill_len);
            memcpy(tx_fill, tx_dma_buf, dma_length);
            tx_fill_len = (uint16_t)(tx_fill_len + dma_length);
        }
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
        uart2_send_text("\r\n");
        line_execute();
        uart2_send_text("> ");
        previous_byte = new_byte;
        return;
    }

    previous_byte = new_byte;
    uart2_send_bytes(&new_byte, 1U);
    if (!line_too_long) {
        if (line_len < LINE_MAX_LEN) {
            line[line_len] = (char)new_byte;
            line_len++;
        } else {
            line_too_long = true;
        }
    }
}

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
