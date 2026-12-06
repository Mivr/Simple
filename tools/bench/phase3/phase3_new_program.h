#ifndef TOOLS_BENCH_PHASE3_PHASE3_NEW_PROGRAM_H
#define TOOLS_BENCH_PHASE3_PHASE3_NEW_PROGRAM_H

#include "lib/base/core/buf.h"

enum { PHASE3_NEW_OUTPUT_BYTES = 262144 };

typedef enum phase3_new_exit { PHASE3_NEW_EXIT_OK = 0, PHASE3_NEW_EXIT_FAIL = 1, PHASE3_NEW_EXIT_USAGE = 2 } phase3_new_exit;

phase3_new_exit phase3_new_program(int count, char **arguments, core_buf_t *out);

#endif
