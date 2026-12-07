// Configura el reloj del sistema y atiende errores no recuperables.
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

    // Confirma y utiliza HSI, que queda activo después del reset.
    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON; // Activa el PLL (Phase-Locked Loop) para elevar la frecuencia.
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLM            = 8U; // Divide HSI entre PLLM para obtener 2 MHz como entrada del VCO.
    RCC_OscInitStruct.PLL.PLLN            = 200U; // Multiplica la entrada del VCO por PLLN para obtener 400 MHz.
    RCC_OscInitStruct.PLL.PLLP            = RCC_PLLP_DIV4; // Divide la salida del VCO por PLLP para obtener 100 MHz.
    RCC_OscInitStruct.PLL.PLLQ            = 4U; // Configura PLLQ; esta salida no alimenta SYSCLK.
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    // Selecciona PLL a 100 MHz y mantiene APB1 dentro de su límite de 50 MHz.
    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_HCLK   |
                                       RCC_CLOCKTYPE_PCLK1  |
                                       RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;   // Mantiene HCLK a 100 MHz con división AHB por uno.
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;     // Divide HCLK entre dos y deja APB1 a 50 MHz.
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;     // Mantiene APB2 a 100 MHz con división por uno.

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK) {
        Error_Handler();
    }

    mco_init();
}

void Error_Handler(void)
{
    __disable_irq();     // Detiene las interrupciones; el LED deja de cambiar y señala el fallo.
    while (1) {
        // Permanece aquí para inspeccionar el error desde el depurador.
    }
}
