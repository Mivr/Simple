#ifndef TOOLS_PARITY_CASES_FEEDBACK_FBCASE_CASES_H
#define TOOLS_PARITY_CASES_FEEDBACK_FBCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { FBCASE_TEXT_BYTES = 1048576, FBCASE_TRANSCRIPT_BYTES = 4194304, FBCASE_DUMP_BYTES = 4194304, FBCASE_SEED_RECORDS = 600 };

typedef enum fbcase_seed { FBCASE_EMPTY = 0, FBCASE_TYPICAL = 1, FBCASE_FULL = 2 } fbcase_seed;

typedef enum fbcase_origin { FBCASE_FROM_FILE = 1, FBCASE_FROM_SWEEP = 2 } fbcase_origin;

typedef enum fbcase_compare { FBCASE_COMPARE_STEPS = 1, FBCASE_COMPARE_TOOLS_LIST = 2 } fbcase_compare;

typedef struct fbcase_def {
    const char *group;
    fbcase_seed seed;
    fbcase_origin origin;
    fbcase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} fbcase_def;

extern const fbcase_def fbcase_cases[];
extern const size_t fbcase_case_count;
extern const char *const fbcase_seed_names[3];

bool fbcase_case_text(const fbcase_def *def, core_buf_t *out);
bool fbcase_case_id(core_str_t text, core_str_t *case_id);
bool fbcase_seed_log(fbcase_seed seed, core_str_t *log);
bool fbcase_seed_base(fbcase_seed seed, core_str_t *dump);
bool fbcase_has_group(const char *group);

#endif
