#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_CASES_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { NTCASE_TEXT_BYTES = 1048576, NTCASE_TRANSCRIPT_BYTES = 4194304, NTCASE_DUMP_BYTES = 4194304, NTCASE_SEED_RECORDS = 600 };

typedef enum { NTCASE_EMPTY = 0, NTCASE_TYPICAL = 1, NTCASE_FULL = 2, NTCASE_STORY = 3, NTCASE_MANY = 4 } ntcase_seed;

typedef enum { NTCASE_FROM_FILE = 1, NTCASE_FROM_SWEEP = 2 } ntcase_origin;

typedef enum { NTCASE_COMPARE_STEPS = 1, NTCASE_COMPARE_TOOLS_LIST = 2 } ntcase_compare;

typedef struct ntcase_def {
    const char *group;
    ntcase_seed seed;
    ntcase_origin origin;
    ntcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} ntcase_def;

extern const ntcase_def ntcase_cases[];
extern const size_t ntcase_case_count;
extern const char *const ntcase_seed_names[5];

bool ntcase_case_text(const ntcase_def *def, core_buf_t *out);
bool ntcase_case_id(core_str_t text, core_str_t *case_id);
bool ntcase_seed_log(ntcase_seed seed, core_str_t *log);
bool ntcase_seed_base(ntcase_seed seed, core_str_t *dump);
bool ntcase_has_group(const char *group);

#endif
