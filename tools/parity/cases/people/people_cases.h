#ifndef TOOLS_PARITY_CASES_PEOPLE_PEOPLE_CASES_H
#define TOOLS_PARITY_CASES_PEOPLE_PEOPLE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    PEOPLE_CASE_TEXT_BYTES = 1048576,
    PEOPLE_TRANSCRIPT_BYTES = 4194304,
    PEOPLE_DUMP_BYTES = 4194304,
    PEOPLE_GROUPS = 10
};

typedef enum people_seed { PEOPLE_SEED_EMPTY = 0, PEOPLE_SEED_FULL = 1 } people_seed;

typedef enum people_origin { PEOPLE_FROM_FILE = 1, PEOPLE_FROM_SWEEP = 2, PEOPLE_FROM_SWEEP_TYPICAL = 3 } people_origin;

typedef enum people_compare { PEOPLE_COMPARE_STEPS = 1, PEOPLE_COMPARE_TOOLS_LIST = 2 } people_compare;

typedef struct people_case_def {
    const char *group;
    people_seed seed;
    people_origin origin;
    people_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} people_case_def;

extern const people_case_def people_cases[];
extern const size_t people_case_count;
extern const char *const people_groups[PEOPLE_GROUPS];

bool people_case_text(const people_case_def *def, core_buf_t *out);
bool people_case_id(core_str_t text, core_str_t *case_id);

#endif
