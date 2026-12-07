// Interfaz pública para configurar y consultar la captura ADC de dos canales.
#ifndef ADC_CAPTURE_H
#define ADC_CAPTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ADC_CAPTURE_SAMPLES 512U

bool adc_capture_init(void);
bool adc_capture_start_joystick(void);
bool adc_capture_is_joystick_mode(void);
bool adc_capture_set_rate(uint32_t samples_per_second);
uint32_t adc_capture_get_rate(void);
bool adc_capture_start(void);
bool adc_capture_is_busy(void);
bool adc_capture_is_ready(void);
bool adc_capture_get_latest(uint16_t *vrx, uint16_t *vry);
bool adc_capture_begin_dump(void);
bool adc_capture_dump_active(void);
bool adc_capture_dump_next(char *line, size_t line_size);

#endif
