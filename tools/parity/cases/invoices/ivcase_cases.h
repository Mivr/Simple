#ifndef TOOLS_PARITY_CASES_INVOICES_IVCASE_CASES_H
#define TOOLS_PARITY_CASES_INVOICES_IVCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { IVCASE_TEXT_BYTES = 1048576, IVCASE_TRANSCRIPT_BYTES = 4194304, IVCASE_DUMP_BYTES = 4194304, IVCASE_SEED_RECORDS = 600 };

typedef enum { IVCASE_EMPTY = 0, IVCASE_TYPICAL = 1, IVCASE_FULL = 2 } ivcase_seed;

typedef enum { IVCASE_FROM_FILE = 1, IVCASE_FROM_SWEEP = 2 } ivcase_origin;

typedef enum { IVCASE_COMPARE_STEPS = 1, IVCASE_COMPARE_TOOLS_LIST = 2 } ivcase_compare;

typedef struct ivcase_def {
    const char *group;
    ivcase_seed seed;
    ivcase_origin origin;
    ivcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} ivcase_def;

extern const ivcase_def ivcase_cases[];
extern const size_t ivcase_case_count;
extern const char *const ivcase_seed_names[3];

bool ivcase_case_text(const ivcase_def *def, core_buf_t *out);
bool ivcase_case_id(core_str_t text, core_str_t *case_id);
bool ivcase_seed_log(ivcase_seed seed, core_str_t *log);
bool ivcase_seed_base(ivcase_seed seed, core_str_t *dump);
bool ivcase_has_group(const char *group);

#endif
