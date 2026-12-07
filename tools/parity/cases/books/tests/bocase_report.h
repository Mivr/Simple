#ifndef TOOLS_PARITY_CASES_BOOKS_TESTS_BOCASE_REPORT_H
#define TOOLS_PARITY_CASES_BOOKS_TESTS_BOCASE_REPORT_H

#include <stddef.h>

#include "lib/base/core/str.h"

size_t bocase_report_difference(const char *label, core_str_t golden, core_str_t fresh);

#endif
