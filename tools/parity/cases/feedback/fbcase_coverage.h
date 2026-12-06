#ifndef TOOLS_PARITY_CASES_FEEDBACK_FBCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_FEEDBACK_FBCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { FBCASE_COVERAGE_NAMES = 128 };

typedef enum fbcase_settler { FBCASE_BY_NOTHING = 0, FBCASE_BY_MODULE = 1, FBCASE_BY_CASE = 2, FBCASE_BY_NOTE = 3 } fbcase_settler;

typedef struct fbcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[FBCASE_COVERAGE_NAMES];
    unsigned char settled[FBCASE_COVERAGE_NAMES];
} fbcase_coverage;

bool fbcase_coverage_scan(fbcase_coverage *result, core_str_t names);
bool fbcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t fbcase_coverage_name(core_str_t names, size_t index);

#endif
