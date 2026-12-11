#ifndef TOOLS_PARITY_CASES_INVOICES_IVCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_INVOICES_IVCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { IVCASE_COVERAGE_NAMES = 128 };

typedef enum { IVCASE_BY_NOTHING = 0, IVCASE_BY_MODULE = 1, IVCASE_BY_CASE = 2, IVCASE_BY_NOTE = 3 } ivcase_settler;

typedef struct ivcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[IVCASE_COVERAGE_NAMES];
    unsigned char settled[IVCASE_COVERAGE_NAMES];
} ivcase_coverage;

bool ivcase_coverage_scan(ivcase_coverage *result, core_str_t names);
bool ivcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t ivcase_coverage_name(core_str_t names, size_t index);

#endif
