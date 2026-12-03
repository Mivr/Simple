#ifndef APPS_DEMO_ROOT_TESTS_CRASH_H
#define APPS_DEMO_ROOT_TESTS_CRASH_H

#include <stdint.h>

#include "ctest/ctest.h"

enum { CRASH_POINTS = 40, CRASH_POINTS_PER_TARGET = 5 };

uint64_t crash_points_of_a_call(void);
void crash_check_point(ctest_t *test, uint64_t point);
void crash_check_range(ctest_t *test, uint64_t from, uint64_t last);

#endif
