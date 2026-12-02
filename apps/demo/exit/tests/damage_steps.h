#ifndef APPS_DEMO_EXIT_TESTS_DAMAGE_STEPS_H
#define APPS_DEMO_EXIT_TESTS_DAMAGE_STEPS_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_damage_cases.h"

typedef void (*damage_build_fn)(exit_case_list *list);

void damage_expect_cases(ctest_t *test, damage_build_fn build, uint32_t minimum);
const exit_damage_case *damage_first_case(damage_build_fn build);

#endif
