#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { MOCASE_COVERAGE_NAMES = 128 };

typedef enum { MOCASE_BY_NOTHING = 0, MOCASE_BY_MODULE = 1, MOCASE_BY_CASE = 2, MOCASE_BY_NOTE = 3 } mocase_settler;

typedef struct mocase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[MOCASE_COVERAGE_NAMES];
    unsigned char settled[MOCASE_COVERAGE_NAMES];
} mocase_coverage;

bool mocase_coverage_scan(mocase_coverage *result, core_str_t names);
bool mocase_coverage_has(core_str_t text, core_str_t needle);
core_str_t mocase_coverage_name(core_str_t names, size_t index);

#endif
