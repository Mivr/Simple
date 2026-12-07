#ifndef TOOLS_PARITY_CASES_POS_PSCASE_CASES_H
#define TOOLS_PARITY_CASES_POS_PSCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { PSCASE_TEXT_BYTES = 1048576, PSCASE_TRANSCRIPT_BYTES = 4194304, PSCASE_DUMP_BYTES = 4194304, PSCASE_SEED_RECORDS = 600 };

typedef enum { PSCASE_EMPTY = 0, PSCASE_TYPICAL = 1, PSCASE_FULL = 2, PSCASE_MENU = 3, PSCASE_BULK = 4 } pscase_seed;

typedef enum { PSCASE_FROM_FILE = 1, PSCASE_FROM_SWEEP = 2 } pscase_origin;

typedef enum { PSCASE_COMPARE_STEPS = 1, PSCASE_COMPARE_TOOLS_LIST = 2 } pscase_compare;

typedef struct pscase_def {
    const char *group;
    pscase_seed seed;
    pscase_origin origin;
    pscase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} pscase_def;

extern const pscase_def pscase_cases[];
extern const size_t pscase_case_count;
extern const char *const pscase_seed_names[5];

bool pscase_case_text(const pscase_def *def, core_buf_t *out);
bool pscase_case_id(core_str_t text, core_str_t *case_id);
bool pscase_seed_log(pscase_seed seed, core_str_t *log);
bool pscase_seed_base(pscase_seed seed, core_str_t *dump);
bool pscase_has_group(const char *group);

#endif
