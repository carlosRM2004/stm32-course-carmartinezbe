/* Core/common/commands.c — command behavior, separate from UART transport */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "stm32f4xx_hal.h"
#include "commands.h"
#include "heartbeat.h"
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

    switch (cmd->id) {
    case CMD_HELP:
        (void)snprintf(reply, reply_size,
                       "commands: help, info, blink <ms>, echo <text>, pwm <0..100>");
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

    case CMD_PWM:
        if (cmd->argc != 1U) {
            (void)snprintf(reply, reply_size, "usage: pwm <0..100>");
        } else if (!parse_uint32(cmd->argv[0], &argument_value)) {
            (void)snprintf(reply, reply_size, "error: '%s' is not a number",
                           cmd->argv[0]);
        } else if (argument_value > 100U) {
            (void)snprintf(reply, reply_size, "error: pwm accepts 0 to 100 %%");
        } else if (!pwm_set_duty(argument_value)) {
            (void)snprintf(reply, reply_size,
                           "error: pwm is not started in this application");
        } else {
            (void)snprintf(reply, reply_size, "ok: pwm %lu %%",
                           (unsigned long)argument_value);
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
