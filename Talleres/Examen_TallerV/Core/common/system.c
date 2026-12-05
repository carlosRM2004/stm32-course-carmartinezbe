/* Core/common/system.c */
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_rcc.h"
#include "system.h"
#include "stm32f4xx_hal_pwr_ex.h"

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE(); //Activa el reloj del PWR (periférico de control de energía) para poder configurar el voltaje del regulador interno
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1); //Configura el regulador interno para un voltaje de 1.2V
    //necesario para alcanzar la frecuencia máxima de 100 MHz

    /* HSI is already on at reset — confirm and use it */
    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON; /* Activa el Phase-Locked Loop */
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI; //Selecciona el HSI como fuente de reloj para el PLL
    RCC_OscInitStruct.PLL.PLLM            = 8U; /* 16 MHz / 8 = 2 MHz */
    RCC_OscInitStruct.PLL.PLLN            = 200U; /* 2 MHz * 200 = 400 MHz */
    RCC_OscInitStruct.PLL.PLLP            = RCC_PLLP_DIV4; /* 400 MHz / 4 = 100 MHz */
    RCC_OscInitStruct.PLL.PLLQ            = 4U; /* 400 MHz / 4 = 100 MHz */
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    /* Select HSI as SYSCLK — all bus dividers set to 1 */
    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_HCLK   |
                                       RCC_CLOCKTYPE_PCLK1  |
                                       RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_HSI;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;   /* HCLK  = 16 MHz */
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;     /* APB1  = 16 MHz */
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;     /* APB2  = 16 MHz */

    /* FLASH_LATENCY_0 = zero wait states, correct for 16 MHz */
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0);
}

void Error_Handler(void)
{
    __disable_irq();     /* stop every interrupt: the heartbeat freezes, a visible "CPU stuck" */
    while (1) {
        /* stay here; the debugger shows where we ended up */
    }
}