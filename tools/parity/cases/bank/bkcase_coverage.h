#ifndef TOOLS_PARITY_CASES_BANK_BKCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_BANK_BKCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { BKCASE_COVERAGE_NAMES = 128 };

typedef enum { BKCASE_BY_NOTHING = 0, BKCASE_BY_MODULE = 1, BKCASE_BY_CASE = 2, BKCASE_BY_NOTE = 3 } bkcase_settler;

typedef struct bkcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[BKCASE_COVERAGE_NAMES];
    unsigned char settled[BKCASE_COVERAGE_NAMES];
} bkcase_coverage;

bool bkcase_coverage_scan(bkcase_coverage *result, core_str_t names);
bool bkcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t bkcase_coverage_name(core_str_t names, size_t index);

#endif
