#ifndef TOOLS_PARITY_CASES_SHIFTS_SHCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_SHIFTS_SHCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { SHCASE_COVERAGE_NAMES = 128 };

typedef enum shcase_settler { SHCASE_BY_NOTHING = 0, SHCASE_BY_MODULE = 1, SHCASE_BY_CASE = 2, SHCASE_BY_NOTE = 3 } shcase_settler;

typedef struct shcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[SHCASE_COVERAGE_NAMES];
    unsigned char settled[SHCASE_COVERAGE_NAMES];
} shcase_coverage;

bool shcase_coverage_scan(shcase_coverage *result, core_str_t names);
bool shcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t shcase_coverage_name(core_str_t names, size_t index);

#endif
