// Configura I2C1 en PB8/PB9 y ofrece operaciones comunes del bus.
#include "stm32f4xx_hal.h"
#include "i2c_bus.h"
#include "system.h"

#define I2C_TIMEOUT_MS  25U

static I2C_HandleTypeDef hi2c1;
static bool initialized = false;

void HAL_I2C_MspInit(I2C_HandleTypeDef *hi2c)
{
    GPIO_InitTypeDef gpio = {0};

    if ((hi2c == NULL) || (hi2c->Instance != I2C1)) {
        return;
    }
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio); // Configura o consulta el periférico GPIO mediante HAL.
}

bool i2c_bus_init(void)
{
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 100000U;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0U;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0U;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
        initialized = false;
        return false;
    }
    initialized = true;
    return true;
}

bool i2c_bus_recover(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t pulse;

    if (initialized) {
        (void)HAL_I2C_DeInit(&hi2c1); // Solicita a HAL la operación indicada para el periférico.
    }
    initialized = false;
    __HAL_RCC_GPIOB_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &gpio); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8 | GPIO_PIN_9, GPIO_PIN_SET); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_Delay(1U); // Solicita a HAL la operación indicada para el periférico.

    // Libera un dispositivo detenido a mitad de byte aplicando hasta nueve pulsos SCL.
    for (pulse = 0U; (pulse < 9U) &&
         (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9) == GPIO_PIN_RESET); pulse++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET); // Configura o consulta el periférico GPIO mediante HAL.
        HAL_Delay(1U); // Solicita a HAL la operación indicada para el periférico.
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET); // Configura o consulta el periférico GPIO mediante HAL.
        HAL_Delay(1U); // Solicita a HAL la operación indicada para el periférico.
    }
    // Genera STOP al liberar SDA mientras SCL está en nivel alto.
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_RESET); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_Delay(1U); // Solicita a HAL la operación indicada para el periférico.
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_Delay(1U); // Solicita a HAL la operación indicada para el periférico.
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_Delay(1U); // Solicita a HAL la operación indicada para el periférico.
    return i2c_bus_init();
}

bool i2c_bus_probe(uint8_t address_7bit)
{
    if (!initialized || (address_7bit > 0x7FU)) {
        return false;
    }
    return HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(address_7bit << 1U),
                                 2U, I2C_TIMEOUT_MS) == HAL_OK;
}

bool i2c_bus_write(uint8_t address_7bit, const uint8_t *data, uint16_t size)
{
    if (!initialized || (data == NULL) || (size == 0U) ||
        (address_7bit > 0x7FU)) {
        return false;
    }
    return HAL_I2C_Master_Transmit(&hi2c1, (uint16_t)(address_7bit << 1U),
                                  (uint8_t *)data, size,
                                  I2C_TIMEOUT_MS) == HAL_OK;
}

bool i2c_bus_write_register(uint8_t address_7bit, uint8_t reg,
                            const uint8_t *data, uint16_t size)
{
    if (!initialized || (data == NULL) || (size == 0U) ||
        (address_7bit > 0x7FU)) {
        return false;
    }
    return HAL_I2C_Mem_Write(&hi2c1, (uint16_t)(address_7bit << 1U), reg,
                             I2C_MEMADD_SIZE_8BIT, (uint8_t *)data, size,
                             I2C_TIMEOUT_MS) == HAL_OK;
}

bool i2c_bus_read_register(uint8_t address_7bit, uint8_t reg,
                           uint8_t *data, uint16_t size)
{
    if (!initialized || (data == NULL) || (size == 0U) ||
        (address_7bit > 0x7FU)) {
        return false;
    }
    return HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(address_7bit << 1U), reg,
                            I2C_MEMADD_SIZE_8BIT, data, size,
                            I2C_TIMEOUT_MS) == HAL_OK;
}
