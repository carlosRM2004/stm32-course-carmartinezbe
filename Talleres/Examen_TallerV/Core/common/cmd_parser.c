/* Core/common/cmd_parser.c — tokenize a command line without hardware access */
#include <stddef.h>
#include <string.h>
#include "cmd_parser.h"

typedef struct {
    const char *name;
    cmd_id_t id;
} cmd_entry_t;

static const cmd_entry_t cmd_table[] = {
    {"help",  CMD_HELP},
    {"info",  CMD_INFO},
    {"blink", CMD_BLINK},
    {"echo",  CMD_ECHO},
    {"pwm",   CMD_PWM}
};

static cmd_id_t cmd_id_from_name(const char *name)
{
    size_t index;

    for (index = 0U; index < (sizeof cmd_table / sizeof cmd_table[0]); index++) {
        if (strcmp(name, cmd_table[index].name) == 0) {
            return cmd_table[index].id;
        }
    }

    return CMD_UNKNOWN;
}

bool cmd_parse(char *line, cmd_t *cmd)
{
    char *cursor;
    uint8_t arg_index;

    if ((line == NULL) || (cmd == NULL)) {
        return false;
    }

    cmd->id = CMD_UNKNOWN;
    cmd->name = NULL;
    cmd->argc = 0U;
    cmd->too_many_args = false;
    for (arg_index = 0U; arg_index < CMD_MAX_ARGS; arg_index++) {
        cmd->argv[arg_index] = NULL;
    }

    cursor = line;
    while (*cursor != '\0') {
        char *word;

        while ((*cursor == ' ') || (*cursor == '\t')) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }

        word = cursor;
        while ((*cursor != '\0') && (*cursor != ' ') && (*cursor != '\t')) {
            cursor++;
        }
        if (*cursor != '\0') {
            *cursor = '\0';
            cursor++;
        }

        if (cmd->name == NULL) {
            cmd->name = word;
            cmd->id = cmd_id_from_name(word);
        } else if (cmd->argc < CMD_MAX_ARGS) {
            cmd->argv[cmd->argc] = word;
            cmd->argc++;
        } else {
            cmd->too_many_args = true;
        }
    }

    return (cmd->name != NULL);
}
