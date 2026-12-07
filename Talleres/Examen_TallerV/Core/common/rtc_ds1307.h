// Tipos e interfaz para leer y configurar fecha y hora del DS1307.
#ifndef RTC_DS1307_H
#define RTC_DS1307_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} rtc_datetime_t;

bool rtc_ds1307_init(void);
bool rtc_ds1307_read(rtc_datetime_t *datetime);
bool rtc_ds1307_set(const rtc_datetime_t *datetime);
bool rtc_ds1307_start(void);
bool rtc_ds1307_is_running(bool *running);

#endif
