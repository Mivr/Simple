#ifndef TOOLS_BENCH_PERF_PERF_PROGRAM_H
#define TOOLS_BENCH_PERF_PERF_PROGRAM_H

#include "lib/base/core/buf.h"

enum {
    PERF_OUTPUT_BYTES = 262144,
    PERF_SIM_FILES = 8,
    PERF_SIM_STORE_BYTES = 134217728,
    PERF_EVENT_FILE_BYTES = 33554432,
    PERF_DIRECTORY_MODE = 0700
};

typedef enum perf_exit { PERF_EXIT_OK = 0, PERF_EXIT_FAIL = 1, PERF_EXIT_USAGE = 2 } perf_exit;

perf_exit perf_program(int count, char **arguments, core_buf_t *out);

#endif
