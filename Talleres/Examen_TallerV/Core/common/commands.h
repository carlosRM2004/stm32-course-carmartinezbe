/* Core/common/commands.h — execute parsed commands and build their replies */
#ifndef COMMANDS_H
#define COMMANDS_H

#include <stddef.h>
#include "cmd_parser.h"

/* Executes cmd and writes one response, without a line ending, into reply. */
void commands_execute(const cmd_t *cmd, char *reply, size_t reply_size);

#endif
