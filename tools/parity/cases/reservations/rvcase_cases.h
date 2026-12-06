#ifndef TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_CASES_H
#define TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { RVCASE_TEXT_BYTES = 1048576, RVCASE_TRANSCRIPT_BYTES = 4194304, RVCASE_DUMP_BYTES = 4194304, RVCASE_SEED_RECORDS = 600 };

typedef enum rvcase_seed { RVCASE_EMPTY = 0, RVCASE_TYPICAL = 1, RVCASE_FULL = 2, RVCASE_POOL = 3, RVCASE_TOP = 4 } rvcase_seed;

typedef enum rvcase_origin { RVCASE_FROM_FILE = 1, RVCASE_FROM_SWEEP = 2 } rvcase_origin;

typedef enum rvcase_compare { RVCASE_COMPARE_STEPS = 1, RVCASE_COMPARE_TOOLS_LIST = 2 } rvcase_compare;

typedef struct rvcase_def {
    const char *group;
    rvcase_seed seed;
    rvcase_origin origin;
    rvcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} rvcase_def;

extern const rvcase_def rvcase_cases[];
extern const size_t rvcase_case_count;
extern const char *const rvcase_seed_names[5];

bool rvcase_case_text(const rvcase_def *def, core_buf_t *out);
bool rvcase_case_id(core_str_t text, core_str_t *case_id);
bool rvcase_seed_log(rvcase_seed seed, core_str_t *log);
bool rvcase_seed_base(rvcase_seed seed, core_str_t *dump);
bool rvcase_has_group(const char *group);

#endif
