#ifndef TOOLS_PARITY_CASES_SHIFTS_SHCASE_CASES_H
#define TOOLS_PARITY_CASES_SHIFTS_SHCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { SHCASE_TEXT_BYTES = 1048576, SHCASE_TRANSCRIPT_BYTES = 4194304, SHCASE_DUMP_BYTES = 4194304, SHCASE_SEED_RECORDS = 600 };

typedef enum shcase_seed { SHCASE_EMPTY = 0, SHCASE_TYPICAL = 1, SHCASE_FULL = 2, SHCASE_SCENE = 3, SHCASE_ORPHAN = 4, SHCASE_GONE = 5 } shcase_seed;

typedef enum shcase_origin { SHCASE_FROM_FILE = 1, SHCASE_FROM_SWEEP = 2 } shcase_origin;

typedef enum shcase_compare { SHCASE_COMPARE_STEPS = 1, SHCASE_COMPARE_TOOLS_LIST = 2 } shcase_compare;

typedef struct shcase_def {
    const char *group;
    shcase_seed seed;
    shcase_origin origin;
    shcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} shcase_def;

extern const shcase_def shcase_cases[];
extern const size_t shcase_case_count;
extern const char *const shcase_seed_names[6];

bool shcase_case_text(const shcase_def *def, core_buf_t *out);
bool shcase_case_id(core_str_t text, core_str_t *case_id);
bool shcase_seed_log(shcase_seed seed, core_str_t *log);
bool shcase_seed_base(shcase_seed seed, core_str_t *dump);
bool shcase_has_group(const char *group);

#endif
