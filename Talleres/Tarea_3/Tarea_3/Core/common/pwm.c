/* Core/common/pwm.c — 1 kHz PWM output on TIM3 channel 1 / PA6 */
#include "stm32f4xx_hal.h"
#include "pwm.h"
#include "system.h"

#define PWM_TIMER_PRESCALER 15U
#define PWM_TIMER_PERIOD    999U

static TIM_HandleTypeDef htim3;
static bool pwm_started = false;
static uint32_t pwm_duty_percent = 0U;

void pwm_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    TIM_OC_InitTypeDef channel = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_TIM3_CLK_ENABLE();

    gpio.Pin       = GPIO_PIN_6;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &gpio);

    htim3.Instance               = TIM3;
    htim3.Init.Prescaler          = PWM_TIMER_PRESCALER;
    htim3.Init.CounterMode        = TIM_COUNTERMODE_UP;
    htim3.Init.Period             = PWM_TIMER_PERIOD;
    htim3.Init.ClockDivision      = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload  = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) {
        Error_Handler();
    }

    channel.OCMode       = TIM_OCMODE_PWM1;
    channel.Pulse        = 0U;
    channel.OCPolarity   = TIM_OCPOLARITY_HIGH;
    channel.OCFastMode   = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &channel, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler();
    }
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler();
    }

    pwm_duty_percent = 0U;
    pwm_started = true;
}

bool pwm_set_duty(uint32_t percent)
{
    if (!pwm_started || (percent > 100U)) {
        return false;
    }

    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, percent * 10U);
    pwm_duty_percent = percent;
    return true;
}

uint32_t pwm_get_duty(void)
{
    return pwm_duty_percent;
}
