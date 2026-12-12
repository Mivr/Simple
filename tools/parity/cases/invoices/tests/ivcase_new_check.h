#ifndef TOOLS_PARITY_CASES_INVOICES_TESTS_IVCASE_NEW_CHECK_H
#define TOOLS_PARITY_CASES_INVOICES_TESTS_IVCASE_NEW_CHECK_H

#include <stddef.h>

#include "ctest/ctest.h"

typedef struct ivcase_held_line {
    const char *old_line;
    const char *new_line;
} ivcase_held_line;

typedef struct ivcase_held {
    const char *group;
    const ivcase_held_line *lines;
    size_t count;
} ivcase_held;

void ivcase_new_check_group(ctest_t *test, const char *group);
void ivcase_new_check_held(ctest_t *test, const ivcase_held *held);

#endif
