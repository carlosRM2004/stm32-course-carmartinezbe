/* Core/common/pwm.h — TIM3 PWM outputs for the common-cathode RGB LED */
#ifndef PWM_H
#define PWM_H

#include <stdbool.h>
#include <stdint.h>

bool pwm_init(void);
bool pwm_set_duty(uint32_t percent);
uint32_t pwm_get_duty(void);
bool pwm_set_rgb(uint32_t red, uint32_t green, uint32_t blue);
bool pwm_set_rgb_static(uint32_t red, uint32_t green, uint32_t blue);
bool pwm_set_enabled(bool enabled);
bool pwm_is_enabled(void);
bool pwm_start_fade(void);
bool pwm_stop_fade(void);
bool pwm_is_fade_mode(void);
void pwm_get_rgb(uint32_t *red, uint32_t *green, uint32_t *blue);
bool pwm_fade_is_active(void);
bool pwm_fade_has_error(void);
bool pwm_set_fade_period(uint32_t period_ms);
uint32_t pwm_get_fade_period(void);

#endif
