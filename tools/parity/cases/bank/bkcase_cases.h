#ifndef TOOLS_PARITY_CASES_BANK_BKCASE_CASES_H
#define TOOLS_PARITY_CASES_BANK_BKCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BKCASE_TEXT_BYTES = 1048576, BKCASE_TRANSCRIPT_BYTES = 4194304, BKCASE_DUMP_BYTES = 4194304, BKCASE_SEED_RECORDS = 600 };

typedef enum { BKCASE_EMPTY = 0, BKCASE_TYPICAL = 1, BKCASE_FULL = 2, BKCASE_STORY = 3, BKCASE_BARE = 4, BKCASE_MANY = 5 } bkcase_seed;

typedef enum { BKCASE_FROM_FILE = 1, BKCASE_FROM_SWEEP = 2 } bkcase_origin;

typedef enum { BKCASE_COMPARE_STEPS = 1, BKCASE_COMPARE_TOOLS_LIST = 2 } bkcase_compare;

typedef struct bkcase_def {
    const char *group;
    bkcase_seed seed;
    bkcase_origin origin;
    bkcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} bkcase_def;

extern const bkcase_def bkcase_cases[];
extern const size_t bkcase_case_count;
extern const char *const bkcase_seed_names[6];

bool bkcase_case_text(const bkcase_def *def, core_buf_t *out);
bool bkcase_case_id(core_str_t text, core_str_t *case_id);
bool bkcase_seed_log(bkcase_seed seed, core_str_t *log);
bool bkcase_seed_base(bkcase_seed seed, core_str_t *dump);
bool bkcase_has_group(const char *group);

#endif
