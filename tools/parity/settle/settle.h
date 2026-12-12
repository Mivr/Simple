#ifndef TOOLS_PARITY_SETTLE_SETTLE_H
#define TOOLS_PARITY_SETTLE_SETTLE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    SETTLE_STEPS = 4096,
    SETTLE_BOOTS = 64,
    SETTLE_RESTARTS = 64,
    SETTLE_PAIRS = 4096,
    SETTLE_SERIES = 64,
    SETTLE_HEAD_BYTES = 256,
    SETTLE_ZONE_MOST = 86400,
    SETTLE_HELD = 16,
    SETTLE_KIND_BYTES = 48,
    SETTLE_MASK_BYTES = 16384,
    SETTLE_LOG_BYTES = 67108864,
    SETTLE_OUT_BYTES = 33554432
};

typedef struct settle_step {
    uint64_t case_s;
    uint64_t landed_s;
} settle_step;

typedef struct settle_boot {
    uint64_t case_s;
    uint64_t boot_s;
    uint64_t rest_s;
} settle_boot;

typedef struct settle_why {
    settle_step moved;
    settle_boot lead;
    bool forward;
    bool booted;
} settle_why;

typedef enum { SETTLE_SAME = 0, SETTLE_SHIFTED = 1, SETTLE_OTHER = 2 } settle_shift;

typedef struct settle_pair {
    uint64_t line;
    core_str_t old_line;
    core_str_t new_line;
    core_str_t old_text;
    core_str_t new_text;
    bool has_old;
    bool has_new;
    bool explained;
    settle_why why;
} settle_pair;

typedef struct settle_exchange {
    core_str_t service;
    core_str_t call;
    core_str_t text;
    bool read;
} settle_exchange;

typedef struct settle_offset_of {
    core_str_t call;
    int64_t offset_us;
} settle_offset_of;

typedef struct settle_poll {
    uint32_t pairs;
    uint32_t skip_pair;
    uint32_t olds;
    uint32_t news;
    uint32_t series;
    settle_pair pair[SETTLE_PAIRS];
    settle_exchange old_item[SETTLE_PAIRS];
    settle_exchange new_item[SETTLE_PAIRS];
    uint32_t matched[SETTLE_PAIRS];
    settle_offset_of offset[SETTLE_SERIES];
} settle_poll;

typedef struct settle_table {
    uint32_t count;
    uint32_t boots;
    uint32_t restarts;
    bool zoned;
    int64_t zone_s;
    core_str_t case_id;
    settle_step step[SETTLE_STEPS];
    settle_boot boot[SETTLE_BOOTS];
    uint64_t restart[SETTLE_RESTARTS];
    settle_poll poll;
    uint32_t helds;
    settle_pair held[SETTLE_HELD];
    core_str_t held_number[SETTLE_HELD];
    char mask_old[SETTLE_MASK_BYTES];
    char mask_new[SETTLE_MASK_BYTES];
    char head_room[SETTLE_HEAD_BYTES];
} settle_table;

typedef enum { SETTLE_EXIT_EXPLAINED = 0, SETTLE_EXIT_LEFTOVERS = 1, SETTLE_EXIT_ERROR = 2 } settle_exit;

bool settle_table_read(core_str_t line, settle_table *table);
bool settle_explain(const settle_table *table, core_str_t old_line, core_str_t new_line, settle_why *why);
settle_shift settle_offset(core_str_t old_line, core_str_t new_line, int64_t *offset_us);
bool settle_poll_judge(settle_poll *poll, uint32_t first, uint32_t count);
bool settle_cut_find(const settle_poll *poll, uint32_t first, uint32_t count, uint32_t *cut);
settle_exit settle_program(core_str_t log, settle_table *table, core_buf_t *entries, core_buf_t *leftovers);

#endif
