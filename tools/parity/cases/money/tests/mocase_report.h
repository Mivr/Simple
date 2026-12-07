#ifndef TOOLS_PARITY_CASES_MONEY_TESTS_MOCASE_REPORT_H
#define TOOLS_PARITY_CASES_MONEY_TESTS_MOCASE_REPORT_H

#include <stddef.h>

#include "lib/base/core/str.h"

size_t mocase_report_difference(const char *label, core_str_t golden, core_str_t fresh);

#endif
