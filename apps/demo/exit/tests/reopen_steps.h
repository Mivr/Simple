#ifndef APPS_DEMO_EXIT_TESTS_REOPEN_STEPS_H
#define APPS_DEMO_EXIT_TESTS_REOPEN_STEPS_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_reopen.h"

void reopen_expect_sound(ctest_t *test, const exit_reopen_findings *found);
void reopen_points(ctest_t *test, exit_first_end end);
void reopen_limit_points(ctest_t *test, exit_first_end end);
void redelivery_death_points(ctest_t *test, uint32_t part, uint32_t parts);

#endif
