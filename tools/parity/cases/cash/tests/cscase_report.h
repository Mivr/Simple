#ifndef TOOLS_PARITY_CASES_CASH_TESTS_CSCASE_REPORT_H
#define TOOLS_PARITY_CASES_CASH_TESTS_CSCASE_REPORT_H

#include <stddef.h>

#include "lib/base/core/str.h"

size_t cscase_report_difference(const char *label, core_str_t golden, core_str_t fresh);

#endif
