/* Core/common/cmd_parser.h — split a text line into a command and arguments */
#ifndef CMD_PARSER_H
#define CMD_PARSER_H

#include <stdbool.h>
#include <stdint.h>

#define CMD_MAX_ARGS 4U

typedef enum {
    CMD_HELP,
    CMD_INFO,
    CMD_BLINK,
    CMD_ECHO,
    CMD_PWM,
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
