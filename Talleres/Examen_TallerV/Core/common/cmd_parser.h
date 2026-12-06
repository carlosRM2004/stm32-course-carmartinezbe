/* Core/common/cmd_parser.h — split a text line into a command and arguments */
#ifndef CMD_PARSER_H
#define CMD_PARSER_H

#include <stdbool.h>
#include <stdint.h>

#define CMD_MAX_ARGS 6U

typedef enum {
    CMD_HELP,
    CMD_INFO,
    CMD_BLINK,
    CMD_ECHO,
    CMD_MCO_SOURCE,
    CMD_MCO_PRESCALER,
    CMD_RTC_GET,
    CMD_RTC_SET,
    CMD_RTC_START,
    CMD_RTC_STATUS,
    CMD_ADC_RATE,
    CMD_ADC_MODE,
    CMD_ADC_CAPTURE,
    CMD_ADC_DUMP,
    CMD_RGB_SET,
    CMD_RGB_FADE,
    CMD_RGB_PERIOD,
    CMD_RGB_STATUS,
    CMD_RGB_MODE,
    CMD_RGB_ON,
    CMD_RGB_OFF,
    CMD_UNKNOWN
} cmd_id_t;

typedef struct {
    cmd_id_t id;
    const char *name;
    uint8_t argc;
    const char *argv[CMD_MAX_ARGS];
    bool too_many_args;
} cmd_t;

/* Splits line in place. Returns false when the line contains no command. */
bool cmd_parse(char *line, cmd_t *cmd);

#endif
