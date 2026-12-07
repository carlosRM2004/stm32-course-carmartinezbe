// Interfaz para ejecutar comandos ya interpretados y crear respuestas.
#ifndef COMMANDS_H
#define COMMANDS_H

#include <stddef.h>
#include "cmd_parser.h"

// Ejecuta cmd y escribe una respuesta sin terminador de línea en reply.
void commands_execute(const cmd_t *cmd, char *reply, size_t reply_size);

#endif
