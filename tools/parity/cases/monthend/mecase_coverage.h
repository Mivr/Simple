#ifndef TOOLS_PARITY_CASES_MONTHEND_MECASE_COVERAGE_H
#define TOOLS_PARITY_CASES_MONTHEND_MECASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { MECASE_COVERAGE_NAMES = 160 };

typedef enum { MECASE_BY_NOTHING = 0, MECASE_BY_MODULE = 1, MECASE_BY_CASE = 2, MECASE_BY_NOTE = 3 } mecase_settler;

typedef struct mecase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[MECASE_COVERAGE_NAMES];
    unsigned char settled[MECASE_COVERAGE_NAMES];
} mecase_coverage;

bool mecase_coverage_scan(mecase_coverage *result, core_str_t names);
bool mecase_coverage_has(core_str_t text, core_str_t needle);
core_str_t mecase_coverage_name(core_str_t names, size_t index);

#endif
