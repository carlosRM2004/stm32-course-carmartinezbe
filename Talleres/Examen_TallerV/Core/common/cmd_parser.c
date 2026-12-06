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
    {"mco_source", CMD_MCO_SOURCE},
    {"mco_prescaler", CMD_MCO_PRESCALER},
    {"rtc_get", CMD_RTC_GET},
    {"rtc_set", CMD_RTC_SET},
    {"rtc_start", CMD_RTC_START},
    {"rtc_status", CMD_RTC_STATUS},
    {"adc_rate", CMD_ADC_RATE},
    {"adc_mode", CMD_ADC_MODE},
    {"adc_capture", CMD_ADC_CAPTURE},
    {"adc_dump", CMD_ADC_DUMP},
    {"rgb_set", CMD_RGB_SET},
    {"rgb_fade", CMD_RGB_FADE},
    {"rgb_period", CMD_RGB_PERIOD},
    {"rgb_status", CMD_RGB_STATUS},
    {"rgb_mode", CMD_RGB_MODE},
    {"rgb_on", CMD_RGB_ON},
    {"rgb_off", CMD_RGB_OFF}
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
