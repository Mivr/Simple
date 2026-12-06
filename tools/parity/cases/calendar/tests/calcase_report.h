#ifndef TOOLS_PARITY_CASES_CALCASE_TESTS_CALCASE_REPORT_H
#define TOOLS_PARITY_CASES_CALCASE_TESTS_CALCASE_REPORT_H

#include <stddef.h>

#include "lib/base/core/str.h"

size_t calcase_report_difference(const char *label, core_str_t golden, core_str_t fresh);

#endif
