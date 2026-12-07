// Valida y ejecuta comandos; app.c se encarga del transporte UART.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "stm32f4xx_hal.h"
#include "commands.h"
#include "heartbeat.h"
#include "mco.h"
#include "i2c_bus.h"
#include "rtc_ds1307.h"
#include "adc_capture.h"
#include "pwm.h"

static bool parse_uint32(const char *text, uint32_t *value);

void commands_execute(const cmd_t *cmd, char *reply, size_t reply_size)
{
    uint32_t argument_value;

    if ((reply == NULL) || (reply_size == 0U)) {
        return;
    }
    reply[0] = '\0';

    if ((cmd == NULL) || (cmd->name == NULL)) {
        (void)snprintf(reply, reply_size, "error: invalid command");
        return;
    }

    if (cmd->too_many_args) {
        (void)snprintf(reply, reply_size, "error: too many arguments");
        return;
    }

    switch (cmd->id) { // Selecciona la rama que corresponda al valor indicado.
    case CMD_HELP:
        (void)snprintf(reply, reply_size,
                       "COMANDOS DISPONIBLES\r\n"
                       "help                         Muestra esta ayuda\r\n"
                       "info                         Estado y tiempo activo\r\n"
                       "blink <ms>                   Periodo del LED PH1\r\n"
                       "echo <texto>                 Repite el texto\r\n"
                       "mco_source <hsi|lse|pll>      Fuente de MCO1\r\n"
                       "mco_prescaler <1|2|3|4|5>     Divisor de MCO1\r\n"
                       "rtc_get                      Lee fecha y hora\r\n"
                       "rtc_set <Y M D h m s>         Ajusta fecha y hora\r\n"
                       "rtc_start                    Inicia el RTC\r\n"
                       "rtc_status                   Estado del RTC\r\n"
                       "adc_rate <Hz>                Frecuencia de muestreo\r\n"
                       "adc_mode joystick            Muestrea el joystick\r\n"
                       "adc_capture                  Captura 512 muestras\r\n"
                       "adc_dump                     Envía la captura\r\n"
                       "rgb_set <R G B>              Intensidad 0..100%%\r\n"
                       "rgb_period <ms>              Periodo 500..5000 ms\r\n"
                       "rgb_status                   Estado del RGB\r\n"
                       "rgb_mode <breath|static>      Modo de iluminación\r\n"
                       "rgb_on                       Enciende con el modo actual\r\n"
                       "rgb_off                      Apaga sin borrar ajustes\r\n"
                       "rgb_fade                     Alias de rgb_mode breath");
        break;

    case CMD_INFO:
        (void)snprintf(reply, reply_size, "uptime %lu ms, blink %lu ms",
                       (unsigned long)HAL_GetTick(),
                       (unsigned long)heartbeat_get_period());
        break;

    case CMD_BLINK:
        if (cmd->argc != 1U) {
            (void)snprintf(reply, reply_size, "error: usage: blink <ms>");
        } else if (!parse_uint32(cmd->argv[0], &argument_value)) {
            (void)snprintf(reply, reply_size, "error: '%s' is not a number",
                           cmd->argv[0]);
        } else if (!heartbeat_set_period(argument_value)) {
            (void)snprintf(reply, reply_size,
                           "error: blink accepts %u to %u ms",
                           (unsigned int)HEARTBEAT_MIN_MS,
                           (unsigned int)HEARTBEAT_MAX_MS);
        } else {
            (void)snprintf(reply, reply_size, "ok: blink %lu ms",
                           (unsigned long)argument_value);
        }
        break;

    case CMD_ECHO: {
        size_t used = 0U;
        uint8_t index;

        for (index = 0U; index < cmd->argc; index++) {
            int written = snprintf(&reply[used], reply_size - used,
                                   "%s%s", (index == 0U) ? "" : " ",
                                   cmd->argv[index]);
            if ((written < 0) || ((size_t)written >= (reply_size - used))) {
                reply[reply_size - 1U] = '\0';
                break;
            }
            used += (size_t)written;
        }
        break;
    }

    case CMD_MCO_SOURCE:
        if (cmd->argc != 1U) {
            (void)snprintf(reply, reply_size, "usage: mco_source <hsi|lse|pll>");
        } else {
            mco_source_t source;
            if (strcmp(cmd->argv[0], "hsi") == 0) {
                source = MCO_SOURCE_HSI;
            } else if (strcmp(cmd->argv[0], "lse") == 0) {
                source = MCO_SOURCE_LSE;
            } else if (strcmp(cmd->argv[0], "pll") == 0) {
                source = MCO_SOURCE_PLL;
            } else {
                (void)snprintf(reply, reply_size, "error: source must be hsi, lse, or pll");
                break;
            }
            if (mco_set_source(source)) {
                (void)snprintf(reply, reply_size, "ok: MCO1 source %s", cmd->argv[0]);
            } else {
                (void)snprintf(reply, reply_size, "error: MCO1 source could not be enabled");
            }
        }
        break;

    case CMD_MCO_PRESCALER:
        if ((cmd->argc != 1U) || !parse_uint32(cmd->argv[0], &argument_value) ||
            !mco_set_prescaler(argument_value)) {
            (void)snprintf(reply, reply_size,
                           "usage: mco_prescaler <1|2|3|4|5>");
        } else {
            (void)snprintf(reply, reply_size, "ok: MCO1 prescaler /%lu",
                           (unsigned long)argument_value);
        }
        break;

    case CMD_RTC_GET: {
        rtc_datetime_t datetime;
        bool read_ok = (cmd->argc == 0U) && rtc_ds1307_read(&datetime);
        if (!read_ok && (cmd->argc == 0U) && i2c_bus_recover()) {
            read_ok = rtc_ds1307_init() && rtc_ds1307_read(&datetime);
        }
        if (!read_ok) {
            (void)snprintf(reply, reply_size, "error: RTC unavailable or oscillator stopped");
        } else {
            (void)snprintf(reply, reply_size, "%04u-%02u-%02u %02u:%02u:%02u",
                           (unsigned int)datetime.year, (unsigned int)datetime.month,
                           (unsigned int)datetime.day, (unsigned int)datetime.hour,
                           (unsigned int)datetime.minute, (unsigned int)datetime.second);
        }
        break;
    }

    case CMD_RTC_SET: {
        rtc_datetime_t datetime;
        uint32_t values[6] = {0U, 0U, 0U, 0U, 0U, 0U};
        uint8_t index;
        bool valid = (cmd->argc == 6U);
        for (index = 0U; valid && (index < 6U); index++) {
            valid = parse_uint32(cmd->argv[index], &values[index]);
        }
        if (!valid || (values[0] > UINT16_MAX) || (values[1] > UINT8_MAX) ||
            (values[2] > UINT8_MAX) || (values[3] > UINT8_MAX) ||
            (values[4] > UINT8_MAX) || (values[5] > UINT8_MAX)) {
            (void)snprintf(reply, reply_size,
                           "usage: rtc_set <year month day hour minute second>");
        } else {
            datetime.year = (uint16_t)values[0];
            datetime.month = (uint8_t)values[1];
            datetime.day = (uint8_t)values[2];
            datetime.hour = (uint8_t)values[3];
            datetime.minute = (uint8_t)values[4];
            datetime.second = (uint8_t)values[5];
            bool set_ok = rtc_ds1307_set(&datetime);
            if (!set_ok && i2c_bus_recover()) {
                set_ok = rtc_ds1307_init() && rtc_ds1307_set(&datetime);
            }
            if (set_ok) {
                (void)snprintf(reply, reply_size, "ok: RTC date and time set");
            } else {
                (void)snprintf(reply, reply_size, "error: RTC write failed or date is invalid");
            }
        }
        break;
    }

    case CMD_RTC_START:
        {
            bool start_ok = (cmd->argc == 0U) && rtc_ds1307_start();
            if (!start_ok && (cmd->argc == 0U) && i2c_bus_recover()) {
                start_ok = rtc_ds1307_init() && rtc_ds1307_start();
            }
            if (!start_ok) {
            (void)snprintf(reply, reply_size, "error: RTC start failed");
            } else {
                (void)snprintf(reply, reply_size, "ok: RTC oscillator started");
            }
        }
        break;

    case CMD_RTC_STATUS: {
        bool running;
        bool status_ok = (cmd->argc == 0U) && rtc_ds1307_is_running(&running);
        if (!status_ok && (cmd->argc == 0U) && i2c_bus_recover()) {
            status_ok = rtc_ds1307_init() && rtc_ds1307_is_running(&running);
        }
        if (!status_ok) {
            (void)snprintf(reply, reply_size, "error: RTC not responding at 0x68");
        } else {
            (void)snprintf(reply, reply_size, "RTC 0x68 %s",
                           running ? "ready, oscillator running" : "ready, oscillator stopped");
        }
        break;
    }

    case CMD_ADC_RATE:
        if ((cmd->argc != 1U) || !parse_uint32(cmd->argv[0], &argument_value) ||
            !adc_capture_set_rate(argument_value)) {
            (void)snprintf(reply, reply_size, "usage: adc_rate <7000..20000 Hz>");
        } else {
            (void)snprintf(reply, reply_size, "ok: ADC sample rate %lu Hz",
                           (unsigned long)adc_capture_get_rate());
        }
        break;

    case CMD_ADC_MODE:
        if ((cmd->argc != 1U) || (strcmp(cmd->argv[0], "joystick") != 0) ||
            !adc_capture_start_joystick()) {
            (void)snprintf(reply, reply_size, "usage: adc_mode joystick (only when not capturing/dumping)");
        } else {
            (void)snprintf(reply, reply_size, "ok: ADC joystick mode, 100 Hz");
        }
        break;

    case CMD_ADC_CAPTURE:
        if ((cmd->argc != 0U) || !adc_capture_start()) {
            (void)snprintf(reply, reply_size, "error: capture busy or ADC unavailable");
        } else {
            (void)snprintf(reply, reply_size, "ok: capture started (%u samples per channel)",
                           ADC_CAPTURE_SAMPLES);
        }
        break;

    case CMD_ADC_DUMP:
        if ((cmd->argc != 0U) || !adc_capture_begin_dump()) {
            (void)snprintf(reply, reply_size, "error: no completed capture; run adc_capture first");
        } else {
            (void)snprintf(reply, reply_size, "ok: ADC dump follows");
        }
        break;

    case CMD_RGB_SET: {
        uint32_t values[3] = {0U, 0U, 0U};
        uint8_t index;
        bool valid = (cmd->argc == 3U);
        for (index = 0U; valid && (index < 3U); index++) {
            valid = parse_uint32(cmd->argv[index], &values[index]) &&
                    (values[index] <= 100U);
        }
        if (!valid || !pwm_set_rgb(values[0], values[1], values[2])) {
            (void)snprintf(reply, reply_size, "usage: rgb_set <red green blue, each 0..100>");
        } else {
            (void)snprintf(reply, reply_size, "ok: RGB %lu %lu %lu percent",
                           (unsigned long)values[0], (unsigned long)values[1],
                           (unsigned long)values[2]);
        }
        break;
    }

    case CMD_RGB_FADE:
        if ((cmd->argc != 0U) || !pwm_start_fade()) {
            (void)snprintf(reply, reply_size, "error: RGB fade could not start");
        } else {
            (void)snprintf(reply, reply_size, "%s",
                           pwm_is_enabled() ? "ok: RGB mode breath" :
                           "ok: RGB mode breath saved; output is off");
        }
        break;

    case CMD_RGB_PERIOD:
        if ((cmd->argc != 1U) || !parse_uint32(cmd->argv[0], &argument_value) ||
            !pwm_set_fade_period(argument_value)) {
            (void)snprintf(reply, reply_size, "usage: rgb_period <500..5000 ms>");
        } else {
            (void)snprintf(reply, reply_size, "ok: RGB breathing period %lu ms",
                           (unsigned long)pwm_get_fade_period());
        }
        break;

    case CMD_RGB_STATUS: {
        uint32_t red = 0U;
        uint32_t green = 0U;
        uint32_t blue = 0U;
        if (cmd->argc != 0U) {
            (void)snprintf(reply, reply_size, "usage: rgb_status");
        } else {
            pwm_get_rgb(&red, &green, &blue);
            (void)snprintf(reply, reply_size,
                           "RGB %s, mode=%s, R=%lu G=%lu B=%lu, period=%lu ms%s",
                           pwm_is_enabled() ? "on" : "off",
                           pwm_is_fade_mode() ? "breath" : "static",
                           (unsigned long)red, (unsigned long)green,
                           (unsigned long)blue,
                           (unsigned long)pwm_get_fade_period(),
                           pwm_fade_has_error() ? ", DMA error" : "");
        }
        break;
    }

    case CMD_RGB_MODE:
        if ((cmd->argc != 1U) ||
            ((strcmp(cmd->argv[0], "breath") != 0) &&
             (strcmp(cmd->argv[0], "static") != 0))) {
            (void)snprintf(reply, reply_size, "usage: rgb_mode <breath|static>");
        } else if ((strcmp(cmd->argv[0], "breath") == 0) ?
                   !pwm_start_fade() : !pwm_stop_fade()) {
            (void)snprintf(reply, reply_size, "error: RGB mode change failed");
        } else {
            (void)snprintf(reply, reply_size, "%s",
                           pwm_is_enabled() ? "ok: RGB mode changed" :
                           "ok: RGB mode saved; output is off");
        }
        break;

    case CMD_RGB_ON:
        if ((cmd->argc != 0U) || !pwm_set_enabled(true) ||
            (pwm_is_fade_mode() && !pwm_start_fade())) {
            (void)snprintf(reply, reply_size, "error: RGB could not turn on");
        } else {
            (void)snprintf(reply, reply_size, "ok: RGB on (%s mode)",
                           pwm_is_fade_mode() ? "breath" : "static");
        }
        break;

    case CMD_RGB_OFF:
        if ((cmd->argc != 0U) || !pwm_set_enabled(false)) {
            (void)snprintf(reply, reply_size, "error: RGB could not turn off");
        } else {
            (void)snprintf(reply, reply_size, "ok: RGB off; mode and levels retained");
        }
        break;

    case CMD_UNKNOWN:
    default:
        (void)snprintf(reply, reply_size,
                       "error: unknown command '%s' (type help)", cmd->name);
        break;
    }
}

static bool parse_uint32(const char *text, uint32_t *value)
{
    uint32_t parsed = 0U;
    const char *cursor = text;

    if ((text == NULL) || (value == NULL) || (*cursor == '\0')) {
        return false;
    }

    while (*cursor != '\0') {
        uint32_t digit;

        if ((*cursor < '0') || (*cursor > '9')) {
            return false;
        }
        digit = (uint32_t)(*cursor - '0');
        if (parsed > ((UINT32_MAX - digit) / 10U)) {
            return false;
        }
        parsed = (parsed * 10U) + digit;
        cursor++;
    }

    *value = parsed;
    return true;
}
