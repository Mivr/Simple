#ifndef APPS_DEMO_EXIT_TESTS_TWICE_STEPS_H
#define APPS_DEMO_EXIT_TESTS_TWICE_STEPS_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_twice.h"

void twice_expect_middle(ctest_t *test, const exit_crash_findings *middle, bool fired);
void twice_points(ctest_t *test, uint32_t part, uint32_t parts);

#endif
