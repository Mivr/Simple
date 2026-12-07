#ifndef TOOLS_LOGGEN_LOGGEN_H
#define TOOLS_LOGGEN_LOGGEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"

enum {
    LOGGEN_FILE_STEPS = 4096,
    LOGGEN_FILE_BYTES = 1048576,
    LOGGEN_UNIT_BYTES = 262144,
    LOGGEN_FILE_SLACK = 4096,
    LOGGEN_ALL_STAGES = 0,
    LOGGEN_START_CLOCK = 1799900000,
    LOGGEN_START_NIGHT = 20831,
    LOGGEN_DAY_SECONDS = 86400,
    LOGGEN_MAX_DAYS = 3650
};

typedef enum { LOGGEN_NORMAL = 0, LOGGEN_FILL = 1 } loggen_variant;

typedef enum { LOGGEN_OK = 0, LOGGEN_DONE, LOGGEN_E_ARG, LOGGEN_E_FULL } loggen_rc;

typedef struct loggen_config {
    uint64_t seed;
    uint32_t days;
    loggen_variant variant;
    uint64_t stages;
} loggen_config;

typedef struct loggen_counts {
    uint32_t entries;
    uint32_t out_entry;
    uint32_t feedback;
    uint32_t payments;
    uint32_t invoices;
    uint32_t statements;
    uint32_t lines;
    uint32_t matches;
    uint32_t notifications;
    uint32_t contracts;
    uint32_t categories;
    uint32_t bookings;
} loggen_counts;

typedef struct loggen_t {
    loggen_config config;
    uint64_t random;
    uint64_t credential_turn;
    int64_t clock;
    int64_t committed_clock;
    uint32_t files;
    uint32_t position;
    uint32_t item;
    uint32_t unit_steps;
    bool unit_ready;
    bool finished;
    loggen_counts counts;
    core_buf_t unit;
    char unit_room[LOGGEN_UNIT_BYTES];
} loggen_t;

bool loggen_start(loggen_t *gen, const loggen_config *config);
loggen_rc loggen_next_file(loggen_t *gen, core_buf_t *file);
uint32_t loggen_files_made(const loggen_t *gen);
uint32_t loggen_stage_count(void);
const char *loggen_stage_name(uint32_t stage);

#endif
