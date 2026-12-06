#ifndef TOOLS_PARITY_CASES_PEOPLE_PEOPLE_COVERAGE_H
#define TOOLS_PARITY_CASES_PEOPLE_PEOPLE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { PEOPLE_COVERAGE_NAMES = 128 };

typedef struct people_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    unsigned char settled[PEOPLE_COVERAGE_NAMES];
} people_coverage;

bool people_coverage_scan(people_coverage *result, core_str_t names);
bool people_coverage_has(core_str_t text, core_str_t needle);
core_str_t people_coverage_name(core_str_t names, size_t index);

#endif
