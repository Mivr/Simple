#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { CSCASE_COVERAGE_NAMES = 160 };

typedef enum { CSCASE_BY_NOTHING = 0, CSCASE_BY_MODULE = 1, CSCASE_BY_CASE = 2, CSCASE_BY_NOTE = 3 } cscase_settler;

typedef struct cscase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[CSCASE_COVERAGE_NAMES];
    unsigned char settled[CSCASE_COVERAGE_NAMES];
} cscase_coverage;

bool cscase_coverage_scan(cscase_coverage *result, core_str_t names);
bool cscase_coverage_has(core_str_t text, core_str_t needle);
core_str_t cscase_coverage_name(core_str_t names, size_t index);

#endif
