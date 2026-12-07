// Configura el LED de latido con el temporizador TIM10.
#include "stm32f4xx_hal.h"
#include "heartbeat.h"
#include "system.h"

#define HB_TIM       TIM10
#define HB_TICK_HZ   10000U        // El contador opera a 10 kHz, por lo que cada tick dura 0.1 ms.
#define HB_LED_PORT  GPIOH
#define HB_LED_PIN   GPIO_PIN_1    // PH1 conecta el LED de estado usado en los talleres.

static TIM_HandleTypeDef htim_hb;  // El manejador del timer solo se utiliza dentro de este módulo.
static volatile uint32_t hb_period_ms;

// TIM10 usa APB2; su reloj puede ser 2 × PCLK2 cuando APB2 tiene divisor.
static uint32_t hb_timer_clock_hz(void)
{
    uint32_t pclk2 = HAL_RCC_GetPCLK2Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE2) == RCC_CFGR_PPRE2_DIV1) {
        return pclk2;
    }
    return 2U * pclk2;
}

void heartbeat_init(uint32_t toggle_ms)
{
    GPIO_InitTypeDef gpio = {0};

    // Habilita los relojes de GPIOH y TIM10 para el LED de latido.
    __HAL_RCC_GPIOH_CLK_ENABLE();
    __HAL_RCC_TIM10_CLK_ENABLE();

    // Configura PH1 como la salida conectada al LED.
    gpio.Pin   = HB_LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HB_LED_PORT, &gpio); // Configura o consulta el periférico GPIO mediante HAL.

    // Calcula y configura los registros del temporizador TIM10.
    hb_period_ms = toggle_ms;
    htim_hb.Instance               = HB_TIM;
    htim_hb.Init.Prescaler         = (hb_timer_clock_hz() / HB_TICK_HZ) - 1U;
    htim_hb.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim_hb.Init.Period            = (toggle_ms * (HB_TICK_HZ / 1000U)) - 1U;
    htim_hb.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim_hb.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_Base_Init(&htim_hb) != HAL_OK) {
        Error_Handler();
    }

    // Habilita la interrupción en NVIC y después inicia el timer.
    HAL_NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 3, 0); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn); // Configura o habilita una interrupción mediante HAL y NVIC.
    if (HAL_TIM_Base_Start_IT(&htim_hb) != HAL_OK) {
        Error_Handler();
    }
}

bool heartbeat_set_period(uint32_t toggle_ms)
{
    if ((toggle_ms < HEARTBEAT_MIN_MS) || (toggle_ms > HEARTBEAT_MAX_MS)) {
        return false;                  // Rechaza el intervalo para mantener visible el parpadeo.
    }
    hb_period_ms = toggle_ms;
    __HAL_TIM_SET_AUTORELOAD(&htim_hb, (toggle_ms * (HB_TICK_HZ / 1000U)) - 1U);
    return true;
}

uint32_t heartbeat_get_period(void)
{
    return hb_period_ms;
}

// ISR y callback HAL que atienden el evento periódico de TIM10.
void TIM1_UP_TIM10_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&htim_hb); // Solicita a HAL la operación indicada para el periférico.
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == HB_TIM) {
        HAL_GPIO_TogglePin(HB_LED_PORT, HB_LED_PIN); // Configura o consulta el periférico GPIO mediante HAL.
    }
}
