#ifndef APPS_DEMO_EXIT_TESTS_CRASH_STEPS_H
#define APPS_DEMO_EXIT_TESTS_CRASH_STEPS_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

void crash_expect_sound(ctest_t *test, const exit_crash_findings *findings);
uint32_t crash_stand_ins_early(uint32_t count, uint32_t *stand_ins);
void crash_points(ctest_t *test, uint32_t part, uint32_t parts);
void redelivery_points(ctest_t *test, uint32_t part, uint32_t parts);
void torn_group(ctest_t *test, uint32_t step_group, bool head);

#endif
