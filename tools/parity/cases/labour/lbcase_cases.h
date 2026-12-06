#ifndef TOOLS_PARITY_CASES_LABOUR_LBCASE_CASES_H
#define TOOLS_PARITY_CASES_LABOUR_LBCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LBCASE_TEXT_BYTES = 1048576, LBCASE_TRANSCRIPT_BYTES = 4194304, LBCASE_DUMP_BYTES = 4194304, LBCASE_SEED_RECORDS = 600 };

typedef enum lbcase_seed { LBCASE_EMPTY = 0, LBCASE_TYPICAL = 1, LBCASE_FULL = 2, LBCASE_SCENE = 3, LBCASE_BUSY = 4 } lbcase_seed;

typedef enum lbcase_origin { LBCASE_FROM_FILE = 1, LBCASE_FROM_SWEEP = 2 } lbcase_origin;

typedef enum lbcase_compare { LBCASE_COMPARE_STEPS = 1, LBCASE_COMPARE_TOOLS_LIST = 2 } lbcase_compare;

typedef struct lbcase_def {
    const char *group;
    lbcase_seed seed;
    lbcase_origin origin;
    lbcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} lbcase_def;

extern const lbcase_def lbcase_cases[];
extern const size_t lbcase_case_count;
extern const char *const lbcase_seed_names[5];

bool lbcase_case_text(const lbcase_def *def, core_buf_t *out);
bool lbcase_case_id(core_str_t text, core_str_t *case_id);
bool lbcase_seed_log(lbcase_seed seed, core_str_t *log);
bool lbcase_seed_base(lbcase_seed seed, core_str_t *dump);
bool lbcase_has_group(const char *group);

#endif
