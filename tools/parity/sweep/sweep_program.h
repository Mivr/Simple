#ifndef TOOLS_PARITY_SWEEP_SWEEP_PROGRAM_H
#define TOOLS_PARITY_SWEEP_SWEEP_PROGRAM_H

#include "lib/base/core/buf.h"

enum { SWEEP_PROGRAM_LIST_BYTES = 1048576, SWEEP_PROGRAM_PATH_BYTES = 4096 };

typedef enum sweep_exit { SWEEP_EXIT_OK = 0, SWEEP_EXIT_FAIL = 1, SWEEP_EXIT_USAGE = 2 } sweep_exit;

sweep_exit sweep_program(int count, char **arguments, core_buf_t *report);

#endif
