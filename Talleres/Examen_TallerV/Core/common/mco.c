// Selecciona la fuente de reloj que se presenta en MCO1.
#include "stm32f4xx_hal.h"
#include "mco.h"
#include "system.h"

static mco_source_t active_source = MCO_SOURCE_HSI;
static uint32_t active_prescaler = 1U;

static uint32_t source_to_hal(mco_source_t source)
{
    switch (source) { // Selecciona la rama que corresponda al valor indicado.
    case MCO_SOURCE_HSI:
        return RCC_MCO1SOURCE_HSI;
    case MCO_SOURCE_LSE:
        return RCC_MCO1SOURCE_LSE;
    case MCO_SOURCE_PLL:
        return RCC_MCO1SOURCE_PLLCLK;
    default:
        return 0xFFFFFFFFU;
    }
}

static uint32_t prescaler_to_hal(uint32_t divisor)
{
    switch (divisor) { // Selecciona la rama que corresponda al valor indicado.
    case 1U:
        return RCC_MCODIV_1;
    case 2U:
        return RCC_MCODIV_2;
    case 3U:
        return RCC_MCODIV_3;
    case 4U:
        return RCC_MCODIV_4;
    case 5U:
        return RCC_MCODIV_5;
    default:
        return 0xFFFFFFFFU;
    }
}

void mco_init(void)
{
    HAL_RCC_MCOConfig(RCC_MCO1, RCC_MCO1SOURCE_HSI, RCC_MCODIV_1); // Solicita a HAL la operación indicada para el periférico.
}

bool mco_set_source(mco_source_t source)
{
    uint32_t hal_source = source_to_hal(source);
    uint32_t hal_prescaler = prescaler_to_hal(active_prescaler);

    if ((hal_source == 0xFFFFFFFFU) || (hal_prescaler == 0xFFFFFFFFU)) {
        return false;
    }
    if (source == MCO_SOURCE_LSE) {
        RCC_OscInitTypeDef oscillator = {0};
        oscillator.OscillatorType = RCC_OSCILLATORTYPE_LSE;
        oscillator.LSEState = RCC_LSE_ON;
        oscillator.PLL.PLLState = RCC_PLL_NONE;
        if (HAL_RCC_OscConfig(&oscillator) != HAL_OK) {
            return false;
        }
    }

    HAL_RCC_MCOConfig(RCC_MCO1, hal_source, hal_prescaler); // Solicita a HAL la operación indicada para el periférico.
    active_source = source;
    return true;
}

bool mco_set_prescaler(uint32_t divisor)
{
    uint32_t hal_source = source_to_hal(active_source);
    uint32_t hal_prescaler = prescaler_to_hal(divisor);

    if ((hal_source == 0xFFFFFFFFU) || (hal_prescaler == 0xFFFFFFFFU)) {
        return false;
    }
    HAL_RCC_MCOConfig(RCC_MCO1, hal_source, hal_prescaler); // Solicita a HAL la operación indicada para el periférico.
    active_prescaler = divisor;
    return true;
}

uint32_t mco_get_prescaler(void)
{
    return active_prescaler;
}

mco_source_t mco_get_source(void)
{
    return active_source;
}
