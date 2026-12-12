#ifndef TOOLS_PARITY_SETTLE_SETTLE_H
#define TOOLS_PARITY_SETTLE_SETTLE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { SETTLE_STEPS = 4096, SETTLE_LOG_BYTES = 67108864, SETTLE_OUT_BYTES = 33554432 };

typedef struct settle_step {
    uint64_t case_s;
    uint64_t landed_s;
} settle_step;

typedef struct settle_table {
    uint32_t count;
    core_str_t case_id;
    settle_step step[SETTLE_STEPS];
} settle_table;

typedef enum { SETTLE_EXIT_EXPLAINED = 0, SETTLE_EXIT_LEFTOVERS = 1, SETTLE_EXIT_ERROR = 2 } settle_exit;

bool settle_table_read(core_str_t line, settle_table *table);
bool settle_explain(const settle_table *table, core_str_t old_line, core_str_t new_line, settle_step *match);
settle_exit settle_program(core_str_t log, settle_table *table, core_buf_t *entries, core_buf_t *leftovers);

#endif
