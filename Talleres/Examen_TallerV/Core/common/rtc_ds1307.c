/* Core/common/rtc_ds1307.c — BCD conversion and DS1307 register access */
#include <stddef.h>
#include "i2c_bus.h"
#include "rtc_ds1307.h"

#define DS1307_ADDRESS       0x68U
#define DS1307_REG_SECONDS   0x00U
#define DS1307_REG_CONTROL   0x07U
#define DS1307_CH_BIT        0x80U

static uint8_t to_bcd(uint8_t value)
{
    return (uint8_t)(((value / 10U) << 4U) | (value % 10U));
}

static bool from_bcd(uint8_t value, uint8_t *decoded)
{
    uint8_t high = (uint8_t)((value >> 4U) & 0x0FU);
    uint8_t low = (uint8_t)(value & 0x0FU);

    if ((decoded == NULL) || (high > 9U) || (low > 9U)) {
        return false;
    }
    *decoded = (uint8_t)(high * 10U + low);
    return true;
}

static bool leap_year(uint16_t year)
{
    return ((year % 4U) == 0U) && (((year % 100U) != 0U) || ((year % 400U) == 0U));
}

static bool datetime_valid(const rtc_datetime_t *datetime)
{
    static const uint8_t days_per_month[12] = {
        31U, 28U, 31U, 30U, 31U, 30U,
        31U, 31U, 30U, 31U, 30U, 31U
    };
    uint8_t max_day;

    if ((datetime == NULL) || (datetime->year < 2000U) ||
        (datetime->year > 2099U) || (datetime->month < 1U) ||
        (datetime->month > 12U) || (datetime->hour > 23U) ||
        (datetime->minute > 59U) || (datetime->second > 59U)) {
        return false;
    }
    max_day = days_per_month[datetime->month - 1U];
    if ((datetime->month == 2U) && leap_year(datetime->year)) {
        max_day = 29U;
    }
    return (datetime->day >= 1U) && (datetime->day <= max_day);
}

bool rtc_ds1307_init(void)
{
    return i2c_bus_probe(DS1307_ADDRESS);
}

bool rtc_ds1307_read(rtc_datetime_t *datetime)
{
    uint8_t registers[7];
    uint8_t day_of_week;
    uint8_t year_in_century;
    uint8_t hour_register;

    if ((datetime == NULL) ||
        !i2c_bus_read_register(DS1307_ADDRESS, DS1307_REG_SECONDS,
                               registers, (uint16_t)sizeof registers)) {
        return false;
    }
    if ((registers[0] & DS1307_CH_BIT) != 0U) {
        return false;
    }
    if (!from_bcd((uint8_t)(registers[0] & 0x7FU), &datetime->second) ||
        !from_bcd((uint8_t)(registers[1] & 0x7FU), &datetime->minute) ||
        !from_bcd((uint8_t)(registers[4] & 0x3FU), &datetime->day) ||
        !from_bcd((uint8_t)(registers[5] & 0x1FU), &datetime->month) ||
        !from_bcd(registers[6], &year_in_century)) {
        return false;
    }

    hour_register = registers[2];
    if ((hour_register & 0x40U) != 0U) {
        uint8_t hour_12;
        if (!from_bcd((uint8_t)(hour_register & 0x1FU), &hour_12) ||
            (hour_12 < 1U) || (hour_12 > 12U)) {
            return false;
        }
        datetime->hour = (uint8_t)(hour_12 % 12U);
        if ((hour_register & 0x20U) != 0U) {
            datetime->hour = (uint8_t)(datetime->hour + 12U);
        }
    } else if (!from_bcd((uint8_t)(hour_register & 0x3FU), &datetime->hour)) {
        return false;
    }
    if (!from_bcd((uint8_t)(registers[3] & 0x07U), &day_of_week)) {
        return false;
    }
    datetime->year = (uint16_t)(2000U + year_in_century);
    return datetime_valid(datetime);
}

bool rtc_ds1307_set(const rtc_datetime_t *datetime)
{
    uint8_t registers[7];
    uint8_t year_in_century;

    if (!datetime_valid(datetime)) {
        return false;
    }
    year_in_century = (uint8_t)(datetime->year - 2000U);
    registers[0] = to_bcd(datetime->second);
    registers[1] = to_bcd(datetime->minute);
    registers[2] = to_bcd(datetime->hour);
    registers[3] = 1U;
    registers[4] = to_bcd(datetime->day);
    registers[5] = to_bcd(datetime->month);
    registers[6] = to_bcd(year_in_century);
    return i2c_bus_write_register(DS1307_ADDRESS, DS1307_REG_SECONDS,
                                  registers, (uint16_t)sizeof registers);
}

bool rtc_ds1307_start(void)
{
    uint8_t seconds;
    if (!i2c_bus_read_register(DS1307_ADDRESS, DS1307_REG_SECONDS, &seconds, 1U)) {
        return false;
    }
    seconds = (uint8_t)(seconds & (uint8_t)~DS1307_CH_BIT);
    return i2c_bus_write_register(DS1307_ADDRESS, DS1307_REG_SECONDS,
                                  &seconds, 1U);
}

bool rtc_ds1307_is_running(bool *running)
{
    uint8_t seconds;
    if ((running == NULL) ||
        !i2c_bus_read_register(DS1307_ADDRESS, DS1307_REG_SECONDS, &seconds, 1U)) {
        return false;
    }
    *running = (seconds & DS1307_CH_BIT) == 0U;
    return true;
}
