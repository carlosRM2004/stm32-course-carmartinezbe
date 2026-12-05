/* Core/common/pwm.h — TIM3 channel 1 PWM output on PA6 (Arduino D12) */
#ifndef PWM_H
#define PWM_H

#include <stdbool.h>
#include <stdint.h>

void pwm_init(void);
bool pwm_set_duty(uint32_t percent);
uint32_t pwm_get_duty(void);

#endif
