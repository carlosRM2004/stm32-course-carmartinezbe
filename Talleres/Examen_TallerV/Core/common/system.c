/* Core/common/system.c */
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_rcc.h"
#include "system.h"
#include "stm32f4xx_hal_pwr_ex.h"
#include "mco.h"

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* HSI is already on at reset — confirm and use it */
    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON; /* Activa el Phase-Locked Loop */
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLM            = 8U; /* 16 MHz / 8 = 2 MHz */
    RCC_OscInitStruct.PLL.PLLN            = 200U; /* 2 MHz * 200 = 400 MHz */
    RCC_OscInitStruct.PLL.PLLP            = RCC_PLLP_DIV4; /* 400 MHz / 4 = 100 MHz */
    RCC_OscInitStruct.PLL.PLLQ            = 4U; /* PLLQ output is not used by SYSCLK */
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* Select the 100 MHz PLL output; keep APB1 within its 50 MHz limit. */
    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_HCLK   |
                                       RCC_CLOCKTYPE_PCLK1  |
                                       RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;   /* HCLK  = 100 MHz */
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;     /* PCLK1 = 50 MHz */
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;     /* PCLK2 = 100 MHz */

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK) {
        Error_Handler();
    }

    mco_init();
}

void Error_Handler(void)
{
    __disable_irq();     /* stop every interrupt: the heartbeat freezes, a visible "CPU stuck" */
    while (1) {
        /* stay here; the debugger shows where we ended up */
    }
}
