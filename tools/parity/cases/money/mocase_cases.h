#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_CASES_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { MOCASE_TEXT_BYTES = 1048576, MOCASE_TRANSCRIPT_BYTES = 4194304, MOCASE_DUMP_BYTES = 4194304, MOCASE_SEED_RECORDS = 600 };

typedef enum { MOCASE_EMPTY = 0, MOCASE_TYPICAL = 1, MOCASE_FULL = 2, MOCASE_WEEK = 3, MOCASE_RUNNING = 4, MOCASE_UNMARKED = 5, MOCASE_CROWD = 6 } mocase_seed;

typedef enum { MOCASE_FROM_FILE = 1, MOCASE_FROM_SWEEP = 2 } mocase_origin;

typedef enum { MOCASE_COMPARE_STEPS = 1, MOCASE_COMPARE_TOOLS_LIST = 2 } mocase_compare;

typedef struct mocase_def {
    const char *group;
    mocase_seed seed;
    mocase_origin origin;
    mocase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} mocase_def;

extern const mocase_def mocase_cases[];
extern const size_t mocase_case_count;
extern const char *const mocase_seed_names[7];

bool mocase_case_text(const mocase_def *def, core_buf_t *out);
bool mocase_case_id(core_str_t text, core_str_t *case_id);
bool mocase_seed_log(mocase_seed seed, core_str_t *log);
bool mocase_seed_base(mocase_seed seed, core_str_t *dump);
bool mocase_has_group(const char *group);

#endif
