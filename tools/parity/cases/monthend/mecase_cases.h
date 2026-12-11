#ifndef TOOLS_PARITY_CASES_MONTHEND_MECASE_CASES_H
#define TOOLS_PARITY_CASES_MONTHEND_MECASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { MECASE_TEXT_BYTES = 1048576, MECASE_TRANSCRIPT_BYTES = 4194304, MECASE_DUMP_BYTES = 4194304, MECASE_SEED_RECORDS = 600 };

typedef enum { MECASE_EMPTY = 0, MECASE_TYPICAL = 1, MECASE_FULL = 2, MECASE_LEDGER = 3 } mecase_seed;

typedef enum { MECASE_FROM_FILE = 1, MECASE_FROM_SWEEP = 2 } mecase_origin;

typedef enum { MECASE_COMPARE_STEPS = 1, MECASE_COMPARE_TOOLS_LIST = 2 } mecase_compare;

typedef struct mecase_def {
    const char *group;
    mecase_seed seed;
    mecase_origin origin;
    mecase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} mecase_def;

extern const mecase_def mecase_cases[];
extern const size_t mecase_case_count;
extern const char *const mecase_seed_names[4];

bool mecase_case_text(const mecase_def *def, core_buf_t *out);
bool mecase_case_id(core_str_t text, core_str_t *case_id);
bool mecase_seed_log(mecase_seed seed, core_str_t *log);
bool mecase_seed_base(mecase_seed seed, core_str_t *dump);
bool mecase_has_group(const char *group);

#endif
