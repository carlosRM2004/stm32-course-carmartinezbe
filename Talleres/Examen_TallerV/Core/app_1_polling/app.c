/* Core/app_1_polling/app.c — Stage 1: polling UART yet */
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "app.h"
#include "stm32f4xx_hal_def.h"
#include "system.h"

#define TX_TIMEOUT_MS 100U //Tiempo límite para aceptar una transmisión
#define RX_TIMEOUT_MS 10U //El tiempo de espera de app_loop() durante un byte
#define TICK_PERIOD_MS 1000U //1000 ms = 1 seg, es decir, un tick cada segundo

static UART_HandleTypeDef huart2; //Solo este documento lo usa

static void uart2_init(void);
static void uart2_send_text(const char *text);

//Se ejecuta después de clock y heartbeat
void app_init(void)
{
    uart2_init();
    uart2_send_text("\r\nStage 1: polling. Type something.\r\n");
}


//Se ejecuta siempre, es llamado desde main().
void app_loop(void)
{
    static uint32_t last_tick_ms = 0U;
    static uint32_t tick_count = 0U;
    uint8_t byte_aux;
    char msg[40];

    //se ejecuta una vez por segundo, muestra que el loop está vivo
    if((HAL_GetTick() - last_tick_ms) >= TICK_PERIOD_MS) {
        last_tick_ms = HAL_GetTick();
        tick_count++;
        (void)snprintf(msg, sizeof msg, "tick %lu at %lu ms\r\n", (unsigned long)tick_count, (unsigned long)last_tick_ms);
        uart2_send_text(msg);
    }

    //espera a RX_TIMEOUT_MS durante un byte, entonces lo describe
    if(HAL_UART_Receive(&huart2, &byte_aux, 1U, RX_TIMEOUT_MS) == HAL_OK) {
        char shown = ((byte_aux >= 0x20U) && (byte_aux < 0x7FU)) ? (char)byte_aux : '.'; (void)snprintf(msg, sizeof msg, "rx: '%c' 0x%02X\r\n", shown, byte_aux);
        uart2_send_text(msg);
    }
}

//Configuración de USART2 para 115200 8N1 en PA2/PA3, de la misma forma que heartbeat_init().
//No hay interrupciones en esta etapa

static void uart2_init(void) {
    GPIO_InitTypeDef gpio = {0};

    //Se habilitan los relojes de USART2 y del GPIOA
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    //Pines: PA2 = TX, PA3 = RX, ambos unidos a USART2 mediante AF7
    gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    //Periférico: 115200 baud, 8N1, transmite y recibe, no tiene flujo de control
    huart2.Instance        = USART2;
    huart2.Init.BaudRate   = 115200U;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits   = UART_STOPBITS_1;
    huart2.Init.Parity     = UART_PARITY_NONE;
    huart2.Init.Mode       = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl  = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if(HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }

    //Para el NVIC no se hace nada, polling no usa interrupciones
}


//Envía un texto y espera a que termine (se bloquee)
static void uart2_send_text(const char *text) {
    (void)HAL_UART_Transmit(&huart2, (const uint8_t *)text, (uint16_t)strlen(text), TX_TIMEOUT_MS);
}
