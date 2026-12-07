// Configura la captura ADC de PA4/PA1 disparada por TIM2 y transferida por DMA.
#include <stdio.h>
#include "stm32f4xx_hal.h"
#include "adc_capture.h"
#include "system.h"

#define ADC_CHANNEL_COUNT       2U
#define ADC_RAW_COUNT           (ADC_CAPTURE_SAMPLES * ADC_CHANNEL_COUNT)
#define ADC_RATE_MIN_HZ         7000U
#define ADC_RATE_MAX_HZ         20000U
#define ADC_TIMER_TICK_HZ       1000000U
#define ADC_JOYSTICK_RATE_HZ    100U

typedef enum {
    ADC_MODE_STOPPED = 0U,
    ADC_MODE_JOYSTICK, // Nombra una opción de este enum.
    ADC_MODE_CAPTURE // Nombra una opción de este enum.
} adc_mode_t;

static ADC_HandleTypeDef hadc1;
static DMA_HandleTypeDef hdma_adc1;
static TIM_HandleTypeDef htim2;
static volatile uint16_t dma_samples[ADC_RAW_COUNT];
static uint16_t vrx_samples[ADC_CAPTURE_SAMPLES];
static uint16_t vry_samples[ADC_CAPTURE_SAMPLES];
static volatile bool capture_busy = false;
static volatile bool capture_complete = false;
static bool samples_ready = false;
static bool adc_initialized = false;
static bool adc_dma_initialized = false;
static bool dump_active = false;
static bool dump_header_pending = false;
static uint16_t dump_index = 0U;
static uint32_t configured_rate_hz = 10000U;
static adc_mode_t adc_mode = ADC_MODE_STOPPED;
static bool adc_running = false;

static uint32_t timer_clock_hz(void)
{
    uint32_t pclk1 = HAL_RCC_GetPCLK1Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE1) == RCC_CFGR_PPRE1_DIV1) {
        return pclk1;
    }
    return 2U * pclk1;
}

static bool timer_set_rate(uint32_t samples_per_second, bool capture_rate)
{
    uint32_t timer_hz = timer_clock_hz();
    uint32_t prescaler_divisor = timer_hz / ADC_TIMER_TICK_HZ;
    uint32_t timer_period;

    if ((samples_per_second == 0U) ||
        (prescaler_divisor == 0U) ||
        ((timer_hz % ADC_TIMER_TICK_HZ) != 0U)) {
        return false;
    }
    timer_period = ADC_TIMER_TICK_HZ / samples_per_second;
    if ((timer_period == 0U) || (timer_period > 65536U)) {
        return false;
    }
    if (HAL_TIM_Base_Stop(&htim2) != HAL_OK) {
        return false;
    }
    __HAL_TIM_SET_PRESCALER(&htim2, prescaler_divisor - 1U);
    __HAL_TIM_SET_AUTORELOAD(&htim2, timer_period - 1U);
    __HAL_TIM_SET_COUNTER(&htim2, 0U);
    (void)HAL_TIM_GenerateEvent(&htim2, TIM_EVENTSOURCE_UPDATE); // Solicita a HAL la operación indicada para el periférico.
    __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
    if (capture_rate) {
        configured_rate_hz = ADC_TIMER_TICK_HZ / timer_period;
    }
    return true;
}

static bool dma_set_mode(uint32_t mode)
{
    if (HAL_DMA_DeInit(&hdma_adc1) != HAL_OK) {
        return false;
    }
    hdma_adc1.Init.Mode = mode;
    return HAL_DMA_Init(&hdma_adc1) == HAL_OK;
}

void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc)
{
    GPIO_InitTypeDef gpio = {0};

    if ((hadc == NULL) || (hadc->Instance != ADC1)) {
        return;
    }
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_1 | GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio); // Configura o consulta el periférico GPIO mediante HAL.

    hdma_adc1.Instance = DMA2_Stream0;
    hdma_adc1.Init.Channel = DMA_CHANNEL_0;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode = DMA_NORMAL;
    hdma_adc1.Init.Priority = DMA_PRIORITY_VERY_HIGH;
    hdma_adc1.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK) {
        adc_dma_initialized = false;
        return;
    }
    __HAL_LINKDMA(hadc, DMA_Handle, hdma_adc1);
    adc_dma_initialized = true;
    HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 4U, 0U); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn); // Configura o habilita una interrupción mediante HAL y NVIC.
}

bool adc_capture_init(void)
{
    ADC_ChannelConfTypeDef channel = {0};
    TIM_MasterConfigTypeDef master = {0};

    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = ENABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = ADC_CHANNEL_COUNT;
    hadc1.Init.DMAContinuousRequests = ENABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SEQ_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        return false;
    }
    if (!adc_dma_initialized) {
        return false;
    }

    channel.Channel = ADC_CHANNEL_4;
    channel.Rank = 1U;
    channel.SamplingTime = ADC_SAMPLETIME_15CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK) {
        return false;
    }
    channel.Channel = ADC_CHANNEL_1;
    channel.Rank = 2U;
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK) {
        return false;
    }

    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = (timer_clock_hz() / ADC_TIMER_TICK_HZ) - 1U;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = (ADC_TIMER_TICK_HZ / configured_rate_hz) - 1U;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK) {
        return false;
    }
    master.MasterOutputTrigger = TIM_TRGO_UPDATE;
    master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &master) != HAL_OK) {
        return false;
    }
    if (!timer_set_rate(configured_rate_hz, true)) {
        return false;
    }
    adc_initialized = true;
    return true;
}

bool adc_capture_set_rate(uint32_t samples_per_second)
{
    if (!adc_initialized || capture_busy ||
        (samples_per_second < ADC_RATE_MIN_HZ) ||
        (samples_per_second > ADC_RATE_MAX_HZ)) {
        return false;
    }
    configured_rate_hz = samples_per_second;
    if (adc_mode != ADC_MODE_JOYSTICK &&
        !timer_set_rate(samples_per_second, true)) {
        return false;
    }
    samples_ready = false;
    return true;
}

uint32_t adc_capture_get_rate(void)
{
    return configured_rate_hz;
}

bool adc_capture_start(void)
{
    if (!adc_initialized || capture_busy || dump_active) {
        return false;
    }
    if (HAL_TIM_Base_Stop(&htim2) != HAL_OK) {
        return false;
    }
    if (adc_running && (HAL_ADC_Stop_DMA(&hadc1) != HAL_OK)) {
        return false;
    }
    adc_running = false;
    if (!dma_set_mode(DMA_NORMAL) || !timer_set_rate(configured_rate_hz, true)) {
        return false;
    }
    __HAL_TIM_SET_COUNTER(&htim2, 0U);
    capture_complete = false;
    samples_ready = false;
    dump_active = false;
    capture_busy = true;
    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)(uintptr_t)dma_samples,
                          ADC_RAW_COUNT) != HAL_OK) {
        capture_busy = false;
        return false;
    }
    adc_running = true;
    adc_mode = ADC_MODE_CAPTURE;
    if (HAL_TIM_Base_Start(&htim2) != HAL_OK) {
        (void)HAL_ADC_Stop_DMA(&hadc1); // Solicita a HAL la operación indicada para el periférico.
        capture_busy = false;
        adc_running = false;
        adc_mode = ADC_MODE_STOPPED;
        return false;
    }
    return true;
}

void DMA2_Stream0_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_adc1); // Solicita a HAL la operación indicada para el periférico.
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if ((hadc != NULL) && (hadc->Instance == ADC1)) {
        if (adc_mode == ADC_MODE_JOYSTICK) {
            return;
        }
        (void)HAL_TIM_Base_Stop(&htim2); // Solicita a HAL la operación indicada para el periférico.
        capture_busy = false;
        adc_running = false;
        adc_mode = ADC_MODE_STOPPED;
        capture_complete = true;
    }
}

bool adc_capture_is_busy(void)
{
    return capture_busy;
}

bool adc_capture_is_ready(void)
{
    uint16_t index;

    if (capture_complete) {
        for (index = 0U; index < ADC_CAPTURE_SAMPLES; index++) {
            vrx_samples[index] = dma_samples[index * ADC_CHANNEL_COUNT];
            vry_samples[index] = dma_samples[(index * ADC_CHANNEL_COUNT) + 1U];
        }
        capture_complete = false;
        samples_ready = true;
    }
    return samples_ready;
}

bool adc_capture_get_latest(uint16_t *vrx, uint16_t *vry)
{
    if ((vrx == NULL) || (vry == NULL)) {
        return false;
    }
    if (adc_mode == ADC_MODE_JOYSTICK) {
        *vrx = dma_samples[0];
        *vry = dma_samples[1];
        return true;
    }
    if (!adc_capture_is_ready()) {
        return false;
    }
    *vrx = vrx_samples[ADC_CAPTURE_SAMPLES - 1U];
    *vry = vry_samples[ADC_CAPTURE_SAMPLES - 1U];
    return true;
}

bool adc_capture_start_joystick(void)
{
    if (!adc_initialized || capture_busy || dump_active) {
        return false;
    }
    (void)HAL_TIM_Base_Stop(&htim2); // Solicita a HAL la operación indicada para el periférico.
    if (adc_running && (HAL_ADC_Stop_DMA(&hadc1) != HAL_OK)) {
        return false;
    }
    adc_running = false;
    if (!dma_set_mode(DMA_CIRCULAR) || !timer_set_rate(ADC_JOYSTICK_RATE_HZ, false)) {
        return false;
    }
    dma_samples[0] = 0U;
    dma_samples[1] = 0U;
    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)(uintptr_t)dma_samples, 2U) != HAL_OK) {
        adc_mode = ADC_MODE_STOPPED;
        return false;
    }
    adc_running = true;
    adc_mode = ADC_MODE_JOYSTICK;
    if (HAL_TIM_Base_Start(&htim2) != HAL_OK) {
        (void)HAL_ADC_Stop_DMA(&hadc1); // Solicita a HAL la operación indicada para el periférico.
        adc_running = false;
        adc_mode = ADC_MODE_STOPPED;
        return false;
    }
    return true;
}

bool adc_capture_is_joystick_mode(void)
{
    return adc_mode == ADC_MODE_JOYSTICK;
}

bool adc_capture_begin_dump(void)
{
    if (!adc_capture_is_ready()) {
        return false;
    }
    dump_index = 0U;
    dump_header_pending = true;
    dump_active = true;
    return true;
}

bool adc_capture_dump_active(void)
{
    return dump_active;
}

bool adc_capture_dump_next(char *line, size_t line_size)
{
    int written;

    if ((line == NULL) || (line_size == 0U) || !dump_active) {
        return false;
    }
    if (dump_header_pending) {
        written = snprintf(line, line_size, "index,vrx,vry\r\n");
        dump_header_pending = false;
    } else {
        written = snprintf(line, line_size, "%u,%u,%u\r\n",
                           (unsigned int)dump_index,
                           (unsigned int)vrx_samples[dump_index],
                           (unsigned int)vry_samples[dump_index]);
        dump_index++;
        if (dump_index >= ADC_CAPTURE_SAMPLES) {
            dump_active = false;
        }
    }
    return (written >= 0) && ((size_t)written < line_size);
}
