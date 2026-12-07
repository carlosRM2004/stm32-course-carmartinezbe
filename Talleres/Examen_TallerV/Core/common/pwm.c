// Genera PWM y el efecto de respiración para el LED RGB de cátodo común.
#include "stm32f4xx_hal.h" // Incluye las declaraciones de la cabecera indicada.
#include "pwm.h" // Incluye las declaraciones de la cabecera indicada.
#include "system.h" // Incluye las declaraciones de la cabecera indicada.

#define PWM_TIMER_PRESCALER 99U // Define PWM_TIMER_PRESCALER con el valor 99U.
#define PWM_TIMER_PERIOD    999U // Define PWM_TIMER_PERIOD con el valor 999U.
#define FADE_MIN_PERIOD_MS  500U // Define FADE_MIN_PERIOD_MS con el valor 500U.
#define FADE_MAX_PERIOD_MS  5000U // Define FADE_MAX_PERIOD_MS con el valor 5000U.
#define FADE_MAX_FRAME_COUNT FADE_MAX_PERIOD_MS // Define FADE_MAX_FRAME_COUNT con el valor FADE_MAX_PERIOD_MS.
#define PWM_CHANNEL_COUNT   3U // Define PWM_CHANNEL_COUNT con el valor 3U.

static TIM_HandleTypeDef htim3;
static DMA_HandleTypeDef hdma_tim3_up;
static uint32_t fade_buffer[FADE_MAX_FRAME_COUNT * PWM_CHANNEL_COUNT];
static uint32_t rgb_duty[3] = {100U, 100U, 100U};
static uint32_t fade_period_ms = 2000U;
static uint32_t fade_frame_count = 2000U;
static bool pwm_started = false;
static bool fade_active = false;
static bool fade_mode_selected = false;
static bool rgb_enabled = true;
static volatile bool fade_dma_error = false;

static void build_fade_pattern(void);
static bool set_rgb_values(uint32_t red, uint32_t green, uint32_t blue,
                           bool preserve_mode);

static uint32_t percent_to_compare(uint32_t percent)
{
    return (percent * (PWM_TIMER_PERIOD + 1U)) / 100U;
}

static void write_rgb_compare(void)
{
    uint32_t red = rgb_enabled ? rgb_duty[0] : 0U;
    uint32_t green = rgb_enabled ? rgb_duty[1] : 0U;
    uint32_t blue = rgb_enabled ? rgb_duty[2] : 0U;

    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, percent_to_compare(red)); // Llama a __HAL_TIM_SET_COMPARE con los argumentos de esta instrucción.
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, percent_to_compare(green)); // Llama a __HAL_TIM_SET_COMPARE con los argumentos de esta instrucción.
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, percent_to_compare(blue)); // Llama a __HAL_TIM_SET_COMPARE con los argumentos de esta instrucción.
}

static bool stop_fade_transfer(void)
{
    if (!fade_active) {
        return true;
    }
    // Detiene nuevas solicitudes antes de abortar DMA y actualizar los registros CCR.
    __HAL_TIM_DISABLE_DMA(&htim3, TIM_DMA_UPDATE); // Llama a __HAL_TIM_DISABLE_DMA con los argumentos de esta instrucción.
    if ((hdma_tim3_up.State == HAL_DMA_STATE_BUSY) &&
        (HAL_DMA_Abort(&hdma_tim3_up) != HAL_OK)) {
        return false;
    }
    htim3.DMABurstState = HAL_DMA_BURST_STATE_READY;
    fade_active = false;
    write_rgb_compare(); // Llama a write_rgb_compare con los argumentos de esta instrucción.
    return true;
}

static bool start_fade_transfer(void)
{
    if (!pwm_started || !rgb_enabled) {
        return false;
    }
    if (fade_active) {
        return true;
    }
    build_fade_pattern(); // Llama a build_fade_pattern con los argumentos de esta instrucción.
    fade_dma_error = false;
    if (HAL_TIM_DMABurst_MultiWriteStart(&htim3, TIM_DMABASE_CCR1,
                                         TIM_DMA_UPDATE, fade_buffer,
                                         TIM_DMABURSTLENGTH_3TRANSFERS,
                                         fade_frame_count * PWM_CHANNEL_COUNT) != HAL_OK) {
        return false;
    }
    fade_active = true;
    return true;
}

static void build_fade_pattern(void)
{
    uint32_t frame;

    for (frame = 0U; frame < fade_frame_count; frame++) { // Controla las iteraciones del bucle con la inicialización, condición e incremento indicados.
        uint32_t level = (frame <= (fade_frame_count / 2U)) ?
                         (frame * 2U) :
                         ((fade_frame_count - frame) * 2U);
        uint32_t factor = (level * (PWM_TIMER_PERIOD + 1U)) / fade_frame_count;

        // El burst DMA de TIM3 escribe rojo (CH1), verde (CH2) y azul (CH3), en ese orden.
        fade_buffer[(frame * PWM_CHANNEL_COUNT)] =
            (rgb_duty[0] * factor) / 100U;
        fade_buffer[(frame * PWM_CHANNEL_COUNT) + 1U] =
            (rgb_duty[1] * factor) / 100U;
        fade_buffer[(frame * PWM_CHANNEL_COUNT) + 2U] =
            (rgb_duty[2] * factor) / 100U;
    }
}

static void rgb_fallback_off(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE(); // Llama a __HAL_RCC_GPIOA_CLK_ENABLE con los argumentos de esta instrucción.
    __HAL_RCC_GPIOB_CLK_ENABLE(); // Llama a __HAL_RCC_GPIOB_CLK_ENABLE con los argumentos de esta instrucción.
    gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &gpio); // Configura o consulta el periférico GPIO mediante HAL.
    gpio.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB, &gpio); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_RESET); // Configura o consulta el periférico GPIO mediante HAL.
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET); // Configura o consulta el periférico GPIO mediante HAL.
}

static bool configure_dma(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE(); // Llama a __HAL_RCC_DMA1_CLK_ENABLE con los argumentos de esta instrucción.
    hdma_tim3_up.Instance = DMA1_Stream2;
    hdma_tim3_up.Init.Channel = DMA_CHANNEL_5;
    hdma_tim3_up.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_tim3_up.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_tim3_up.Init.MemInc = DMA_MINC_ENABLE;
    hdma_tim3_up.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    hdma_tim3_up.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    hdma_tim3_up.Init.Mode = DMA_CIRCULAR;
    hdma_tim3_up.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_tim3_up.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_tim3_up) != HAL_OK) {
        return false;
    }
    __HAL_LINKDMA(&htim3, hdma[TIM_DMA_ID_UPDATE], hdma_tim3_up); // Llama a __HAL_LINKDMA con los argumentos de esta instrucción.
    HAL_NVIC_SetPriority(DMA1_Stream2_IRQn, 5U, 0U); // Configura o habilita una interrupción mediante HAL y NVIC.
    HAL_NVIC_EnableIRQ(DMA1_Stream2_IRQn); // Configura o habilita una interrupción mediante HAL y NVIC.
    return true;
}

bool pwm_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    TIM_OC_InitTypeDef channel = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE(); // Llama a __HAL_RCC_GPIOA_CLK_ENABLE con los argumentos de esta instrucción.
    __HAL_RCC_GPIOB_CLK_ENABLE(); // Llama a __HAL_RCC_GPIOB_CLK_ENABLE con los argumentos de esta instrucción.
    __HAL_RCC_TIM3_CLK_ENABLE(); // Llama a __HAL_RCC_TIM3_CLK_ENABLE con los argumentos de esta instrucción.

    gpio.Pin       = GPIO_PIN_6;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &gpio); // Configura o consulta el periférico GPIO mediante HAL.
    gpio.Pin = GPIO_PIN_7;
    HAL_GPIO_Init(GPIOA, &gpio); // Configura o consulta el periférico GPIO mediante HAL.
    gpio.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB, &gpio); // Configura o consulta el periférico GPIO mediante HAL.

    htim3.Instance               = TIM3;
    htim3.Init.Prescaler          = PWM_TIMER_PRESCALER;
    htim3.Init.CounterMode        = TIM_COUNTERMODE_UP;
    htim3.Init.Period             = PWM_TIMER_PERIOD;
    htim3.Init.ClockDivision      = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload  = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }

    channel.OCMode       = TIM_OCMODE_PWM1;
    channel.Pulse        = 0U;
    channel.OCPolarity   = TIM_OCPOLARITY_HIGH;
    channel.OCFastMode   = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &channel, TIM_CHANNEL_1) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &channel, TIM_CHANNEL_2) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &channel, TIM_CHANNEL_3) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }
    if (!configure_dma()) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }
    fade_dma_error = false;
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3) != HAL_OK) {
        rgb_fallback_off(); // Llama a rgb_fallback_off con los argumentos de esta instrucción.
        return false;
    }

    pwm_started = true;
    return true;
}

bool pwm_set_duty(uint32_t percent)
{
    if (!pwm_started || (percent > 100U)) {
        return false;
    }

    return pwm_set_rgb(percent, percent, percent);
}

uint32_t pwm_get_duty(void)
{
    return rgb_duty[0];
}

bool pwm_set_rgb(uint32_t red, uint32_t green, uint32_t blue)
{
    return set_rgb_values(red, green, blue, true);
}

bool pwm_set_rgb_static(uint32_t red, uint32_t green, uint32_t blue)
{
    return set_rgb_values(red, green, blue, false);
}

static bool set_rgb_values(uint32_t red, uint32_t green, uint32_t blue,
                           bool preserve_mode)
{
    bool resume_fade = fade_mode_selected;

    if (!pwm_started || (red > 100U) || (green > 100U) || (blue > 100U)) {
        return false;
    }
    if (fade_active && !stop_fade_transfer()) {
        return false;
    }
    if (!preserve_mode) {
        fade_mode_selected = false;
    }
    rgb_duty[0] = red;
    rgb_duty[1] = green;
    rgb_duty[2] = blue;
    write_rgb_compare(); // Llama a write_rgb_compare con los argumentos de esta instrucción.
    if (preserve_mode && resume_fade && rgb_enabled) {
        return start_fade_transfer();
    }
    return true;
}

bool pwm_set_enabled(bool enabled)
{
    if (!pwm_started) {
        return false;
    }
    if (!enabled && fade_active && !stop_fade_transfer()) {
        return false;
    }
    rgb_enabled = enabled;
    write_rgb_compare(); // Llama a write_rgb_compare con los argumentos de esta instrucción.
    if (enabled && fade_mode_selected && !start_fade_transfer()) {
        return false;
    }
    return true;
}

bool pwm_is_enabled(void)
{
    return rgb_enabled;
}

bool pwm_start_fade(void)
{
    if (!pwm_started) {
        return false;
    }
    if (!rgb_enabled) {
        fade_mode_selected = true;
        return true;
    }
    if (!start_fade_transfer()) {
        return false;
    }
    fade_mode_selected = true;
    return true;
}

bool pwm_stop_fade(void)
{
    fade_mode_selected = false;
    return stop_fade_transfer();
}

bool pwm_is_fade_mode(void)
{
    return fade_mode_selected;
}

void pwm_get_rgb(uint32_t *red, uint32_t *green, uint32_t *blue)
{
    if ((red != NULL) && (green != NULL) && (blue != NULL)) {
        *red = rgb_duty[0];
        *green = rgb_duty[1];
        *blue = rgb_duty[2];
    }
}

bool pwm_fade_is_active(void)
{
    return fade_active;
}

bool pwm_fade_has_error(void)
{
    return fade_dma_error;
}

void HAL_TIM_ErrorCallback(TIM_HandleTypeDef *htim)
{
    if ((htim != NULL) && (htim->Instance == TIM3)) {
        __HAL_TIM_DISABLE_DMA(htim, TIM_DMA_UPDATE); // Llama a __HAL_TIM_DISABLE_DMA con los argumentos de esta instrucción.
        __HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_1, 0U); // Llama a __HAL_TIM_SET_COMPARE con los argumentos de esta instrucción.
        __HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_2, 0U); // Llama a __HAL_TIM_SET_COMPARE con los argumentos de esta instrucción.
        __HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_3, 0U); // Llama a __HAL_TIM_SET_COMPARE con los argumentos de esta instrucción.
        fade_active = false;
        fade_dma_error = true;
    }
}

bool pwm_set_fade_period(uint32_t period_ms)
{
    bool resume_fade = fade_active;

    if ((period_ms < FADE_MIN_PERIOD_MS) || (period_ms > FADE_MAX_PERIOD_MS)) {
        return false;
    }
    if (resume_fade && !stop_fade_transfer()) {
        return false;
    }
    fade_period_ms = period_ms;
    fade_frame_count = period_ms;
    if (resume_fade) {
        return start_fade_transfer();
    }
    return true;
}

uint32_t pwm_get_fade_period(void)
{
    return fade_period_ms;
}

void DMA1_Stream2_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_tim3_up); // Solicita a HAL la operación indicada para el periférico.
}
