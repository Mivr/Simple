#ifndef TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_RESERVATIONS_RVCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { RVCASE_COVERAGE_NAMES = 128 };

typedef enum rvcase_settler { RVCASE_BY_NOTHING = 0, RVCASE_BY_MODULE = 1, RVCASE_BY_CASE = 2, RVCASE_BY_NOTE = 3 } rvcase_settler;

typedef struct rvcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[RVCASE_COVERAGE_NAMES];
    unsigned char settled[RVCASE_COVERAGE_NAMES];
} rvcase_coverage;

bool rvcase_coverage_scan(rvcase_coverage *result, core_str_t names);
bool rvcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t rvcase_coverage_name(core_str_t names, size_t index);

#endif
