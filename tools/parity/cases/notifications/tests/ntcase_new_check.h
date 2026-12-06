#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_TESTS_NTCASE_NEW_CHECK_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_TESTS_NTCASE_NEW_CHECK_H

#include "ctest/ctest.h"

void ntcase_new_check_group(ctest_t *test, const char *group);
void ntcase_new_check_held(ctest_t *test, const char *group, const char *old_line, const char *new_line);

#endif
