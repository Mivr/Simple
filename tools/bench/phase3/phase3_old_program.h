#ifndef TOOLS_BENCH_PHASE3_PHASE3_OLD_PROGRAM_H
#define TOOLS_BENCH_PHASE3_PHASE3_OLD_PROGRAM_H

#include "lib/base/core/buf.h"

enum { PHASE3_OLD_OUTPUT_BYTES = 65536 };

typedef enum phase3_old_exit { PHASE3_OLD_EXIT_OK = 0, PHASE3_OLD_EXIT_FAIL = 1, PHASE3_OLD_EXIT_USAGE = 2 } phase3_old_exit;

phase3_old_exit phase3_old_program(int count, char **arguments, core_buf_t *out);

#endif
