// Tipos e interfaz para interpretar comandos de texto.
#ifndef CMD_PARSER_H
#define CMD_PARSER_H

#include <stdbool.h>
#include <stdint.h>

#define CMD_MAX_ARGS 6U

typedef enum {
    CMD_HELP, // Nombra una opción de este enum.
    CMD_INFO, // Nombra una opción de este enum.
    CMD_BLINK, // Nombra una opción de este enum.
    CMD_ECHO, // Nombra una opción de este enum.
    CMD_MCO_SOURCE, // Nombra una opción de este enum.
    CMD_MCO_PRESCALER, // Nombra una opción de este enum.
    CMD_RTC_GET, // Nombra una opción de este enum.
    CMD_RTC_SET, // Nombra una opción de este enum.
    CMD_RTC_START, // Nombra una opción de este enum.
    CMD_RTC_STATUS, // Nombra una opción de este enum.
    CMD_ADC_RATE, // Nombra una opción de este enum.
    CMD_ADC_MODE, // Nombra una opción de este enum.
    CMD_ADC_CAPTURE, // Nombra una opción de este enum.
    CMD_ADC_DUMP, // Nombra una opción de este enum.
    CMD_RGB_SET, // Nombra una opción de este enum.
    CMD_RGB_FADE, // Nombra una opción de este enum.
    CMD_RGB_PERIOD, // Nombra una opción de este enum.
    CMD_RGB_STATUS, // Nombra una opción de este enum.
    CMD_RGB_MODE, // Nombra una opción de este enum.
    CMD_RGB_ON, // Nombra una opción de este enum.
    CMD_RGB_OFF, // Nombra una opción de este enum.
    CMD_UNKNOWN // Nombra una opción de este enum.
} cmd_id_t;

typedef struct {
    cmd_id_t id;
    const char *name;
    uint8_t argc;
    const char *argv[CMD_MAX_ARGS];
    bool too_many_args;
} cmd_t;

// Separa line en el mismo buffer y devuelve false si no encuentra un comando.
bool cmd_parse(char *line, cmd_t *cmd);

#endif
