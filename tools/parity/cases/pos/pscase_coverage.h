#ifndef TOOLS_PARITY_CASES_POS_PSCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_POS_PSCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { PSCASE_COVERAGE_NAMES = 128 };

typedef enum { PSCASE_BY_NOTHING = 0, PSCASE_BY_MODULE = 1, PSCASE_BY_CASE = 2, PSCASE_BY_NOTE = 3 } pscase_settler;

typedef struct pscase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[PSCASE_COVERAGE_NAMES];
    unsigned char settled[PSCASE_COVERAGE_NAMES];
} pscase_coverage;

bool pscase_coverage_scan(pscase_coverage *result, core_str_t names);
bool pscase_coverage_has(core_str_t text, core_str_t needle);
core_str_t pscase_coverage_name(core_str_t names, size_t index);

#endif
