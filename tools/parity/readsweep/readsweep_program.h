#ifndef TOOLS_PARITY_READSWEEP_READSWEEP_PROGRAM_H
#define TOOLS_PARITY_READSWEEP_READSWEEP_PROGRAM_H

#include "lib/base/core/buf.h"

enum { READSWEEP_DUMP_BYTES = 67108864, READSWEEP_CASE_CALLS = 2000, READSWEEP_CASE_BYTES = 1048576, READSWEEP_PATH_BYTES = 4096 };

typedef enum { READSWEEP_EXIT_OK = 0, READSWEEP_EXIT_FAIL = 1, READSWEEP_EXIT_USAGE = 2 } readsweep_exit;

readsweep_exit readsweep_program(int count, char **arguments, core_buf_t *report);

#endif
