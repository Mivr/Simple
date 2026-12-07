#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { NTCASE_COVERAGE_NAMES = 128 };

typedef enum { NTCASE_BY_NOTHING = 0, NTCASE_BY_MODULE = 1, NTCASE_BY_CASE = 2, NTCASE_BY_NOTE = 3 } ntcase_settler;

typedef struct ntcase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[NTCASE_COVERAGE_NAMES];
    unsigned char settled[NTCASE_COVERAGE_NAMES];
} ntcase_coverage;

bool ntcase_coverage_scan(ntcase_coverage *result, core_str_t names);
bool ntcase_coverage_has(core_str_t text, core_str_t needle);
core_str_t ntcase_coverage_name(core_str_t names, size_t index);

#endif
