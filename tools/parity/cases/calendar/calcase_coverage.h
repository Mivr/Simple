#ifndef TOOLS_PARITY_CASES_RESERVATIONS_CALCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_RESERVATIONS_CALCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { CALCASE_COVERAGE_NAMES = 128 };

typedef enum calcase_settler { CALCASE_BY_NOTHING = 0, CALCASE_BY_MODULE = 1, CALCASE_BY_CASE = 2, CALCASE_BY_NOTE = 3 } calcase_settler;

typedef struct calcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[CALCASE_COVERAGE_NAMES];
    unsigned char settled[CALCASE_COVERAGE_NAMES];
} calcase_coverage;

bool calcase_coverage_scan(calcase_coverage *result, core_str_t names);
bool calcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t calcase_coverage_name(core_str_t names, size_t index);

#endif
