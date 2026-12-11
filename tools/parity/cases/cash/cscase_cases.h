#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_CASES_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { CSCASE_TEXT_BYTES = 1048576, CSCASE_TRANSCRIPT_BYTES = 4194304, CSCASE_DUMP_BYTES = 4194304, CSCASE_SEED_RECORDS = 600 };

typedef enum { CSCASE_EMPTY = 0, CSCASE_TYPICAL = 1, CSCASE_FULL = 2, CSCASE_LEDGER = 3 } cscase_seed;

typedef enum { CSCASE_FROM_FILE = 1, CSCASE_FROM_SWEEP = 2 } cscase_origin;

typedef enum { CSCASE_COMPARE_STEPS = 1, CSCASE_COMPARE_TOOLS_LIST = 2 } cscase_compare;

typedef struct cscase_def {
    const char *group;
    cscase_seed seed;
    cscase_origin origin;
    cscase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} cscase_def;

extern const cscase_def cscase_cases[];
extern const size_t cscase_case_count;
extern const char *const cscase_seed_names[4];

bool cscase_case_text(const cscase_def *def, core_buf_t *out);
bool cscase_case_id(core_str_t text, core_str_t *case_id);
bool cscase_seed_log(cscase_seed seed, core_str_t *log);
bool cscase_seed_base(cscase_seed seed, core_str_t *dump);
bool cscase_has_group(const char *group);

#endif
