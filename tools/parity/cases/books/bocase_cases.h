#ifndef TOOLS_PARITY_CASES_BOOKS_BOCASE_CASES_H
#define TOOLS_PARITY_CASES_BOOKS_BOCASE_CASES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BOCASE_TEXT_BYTES = 1048576, BOCASE_TRANSCRIPT_BYTES = 4194304, BOCASE_DUMP_BYTES = 4194304, BOCASE_SEED_RECORDS = 600 };

typedef enum { BOCASE_EMPTY = 0, BOCASE_TYPICAL = 1, BOCASE_FULL = 2, BOCASE_STORY = 3 } bocase_seed;

typedef enum { BOCASE_FROM_FILE = 1, BOCASE_FROM_SWEEP = 2 } bocase_origin;

typedef enum { BOCASE_COMPARE_STEPS = 1, BOCASE_COMPARE_TOOLS_LIST = 2 } bocase_compare;

typedef struct bocase_def {
    const char *group;
    bocase_seed seed;
    bocase_origin origin;
    bocase_compare compare;
    const unsigned char *file;
    const size_t *file_length;
    const char *action;
    const char *suffix;
} bocase_def;

extern const bocase_def bocase_cases[];
extern const size_t bocase_case_count;
extern const char *const bocase_seed_names[4];

bool bocase_case_text(const bocase_def *def, core_buf_t *out);
bool bocase_case_id(core_str_t text, core_str_t *case_id);
bool bocase_seed_log(bocase_seed seed, core_str_t *log);
bool bocase_seed_base(bocase_seed seed, core_str_t *dump);
bool bocase_has_group(const char *group);

#endif
