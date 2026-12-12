#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_TESTS_NTCASE_NEW_CHECK_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_TESTS_NTCASE_NEW_CHECK_H

#include <stddef.h>

#include "ctest/ctest.h"

typedef struct ntcase_held_line {
    const char *old_line;
    const char *new_line;
} ntcase_held_line;

typedef struct ntcase_held {
    const char *group;
    const ntcase_held_line *lines;
    size_t count;
} ntcase_held;

void ntcase_new_check_group(ctest_t *test, const char *group);
void ntcase_new_check_held(ctest_t *test, const ntcase_held *held);

#endif
