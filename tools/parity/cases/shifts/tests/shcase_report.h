#ifndef TOOLS_PARITY_CASES_SHIFTS_TESTS_SHCASE_REPORT_H
#define TOOLS_PARITY_CASES_SHIFTS_TESTS_SHCASE_REPORT_H

#include <stddef.h>

#include "lib/base/core/str.h"

size_t shcase_report_difference(const char *label, core_str_t golden, core_str_t fresh);

#endif
