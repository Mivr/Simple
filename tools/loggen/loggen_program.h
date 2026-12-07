#ifndef TOOLS_LOGGEN_LOGGEN_PROGRAM_H
#define TOOLS_LOGGEN_LOGGEN_PROGRAM_H

#include "lib/base/core/buf.h"

typedef enum { LOGGEN_EXIT_OK = 0, LOGGEN_EXIT_FAIL = 1, LOGGEN_EXIT_USAGE = 2 } loggen_exit;

loggen_exit loggen_program(int count, char **arguments, core_buf_t *report);

#endif
