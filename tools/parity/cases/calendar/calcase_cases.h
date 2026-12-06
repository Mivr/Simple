#ifndef TOOLS_PARITY_CASES_CALCASE_CALCASE_CASES_H
#define TOOLS_PARITY_CASES_CALCASE_CALCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CALCASE_CASE_TEXT_BYTES = 1048576,
    CALCASE_TRANSCRIPT_BYTES = 4194304,
    CALCASE_DUMP_BYTES = 4194304,
    CALCASE_GROUPS = 12,
    CALCASE_SEED_RECORDS = 600
};

typedef enum calcase_seed {
    CALCASE_SEED_EMPTY = 0,
    CALCASE_SEED_TYPICAL = 1,
    CALCASE_SEED_NIGHTS = 2,
    CALCASE_SEED_UPCOMING = 3,
    CALCASE_SEED_SERIES = 4,
    CALCASE_SEED_PAGES = 5,
    CALCASE_SEED_BAD_NAME = 6,
    CALCASE_SEED_BAD_SERIES = 7,
    CALCASE_SEED_CONFORMANCE = 8
} calcase_seed;

typedef enum calcase_origin { CALCASE_FROM_FILE = 1, CALCASE_FROM_SWEEP = 2 } calcase_origin;

typedef enum calcase_compare { CALCASE_COMPARE_STEPS = 1, CALCASE_COMPARE_TOOLS_LIST = 2 } calcase_compare;

typedef struct calcase_case_def {
    const char *group;
    calcase_seed seed;
    calcase_origin origin;
    calcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} calcase_case_def;

extern const calcase_case_def calcase_cases[];
extern const size_t calcase_case_count;
extern const char *const calcase_groups[CALCASE_GROUPS];

bool calcase_case_text(const calcase_case_def *def, core_buf_t *out);
bool calcase_case_id(core_str_t text, core_str_t *case_id);
bool calcase_seed_log(calcase_seed seed, core_str_t *log);

#endif
