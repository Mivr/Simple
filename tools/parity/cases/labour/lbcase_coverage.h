#ifndef TOOLS_PARITY_CASES_LABOUR_LBCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_LABOUR_LBCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { LBCASE_COVERAGE_NAMES = 128 };

typedef enum lbcase_settler { LBCASE_BY_NOTHING = 0, LBCASE_BY_MODULE = 1, LBCASE_BY_CASE = 2, LBCASE_BY_NOTE = 3 } lbcase_settler;

typedef struct lbcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[LBCASE_COVERAGE_NAMES];
    unsigned char settled[LBCASE_COVERAGE_NAMES];
} lbcase_coverage;

bool lbcase_coverage_scan(lbcase_coverage *result, core_str_t names);
bool lbcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t lbcase_coverage_name(core_str_t names, size_t index);

#endif
