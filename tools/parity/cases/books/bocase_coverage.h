#ifndef TOOLS_PARITY_CASES_BOOKS_BOCASE_COVERAGE_H
#define TOOLS_PARITY_CASES_BOOKS_BOCASE_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum { BOCASE_COVERAGE_NAMES = 128 };

typedef enum { BOCASE_BY_NOTHING = 0, BOCASE_BY_MODULE = 1, BOCASE_BY_CASE = 2, BOCASE_BY_NOTE = 3 } bocase_settler;

typedef struct bocase_coverage {
    size_t names;
    size_t cases;
    size_t blocks;
    size_t expectations;
    size_t unknown_names;
    size_t missed_expectations;
    size_t wrong_claims;
    unsigned char claimed[BOCASE_COVERAGE_NAMES];
    unsigned char settled[BOCASE_COVERAGE_NAMES];
} bocase_coverage;

bool bocase_coverage_scan(bocase_coverage *result, core_str_t names);
bool bocase_coverage_has(core_str_t text, core_str_t needle);
core_str_t bocase_coverage_name(core_str_t names, size_t index);

#endif
