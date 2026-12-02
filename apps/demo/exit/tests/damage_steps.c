#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/damage_steps.h"

enum { DAMAGE_SHIFT = 1024 };

static exit_damage_case cases[EXIT_DAMAGE_CASES];
static exit_damage_findings found;

static uint32_t build_cases(damage_build_fn build) {
    exit_case_list list = {.cases = cases, .cap = EXIT_DAMAGE_CASES, .count = 0};
    if (!exit_damage_prepare()) return 0;
    build(&list);
    return list.count;
}

void damage_expect_cases(ctest_t *test, damage_build_fn build, uint32_t minimum) {
    uint32_t count = build_cases(build);
    CHECK(test, count >= minimum && count < EXIT_DAMAGE_CASES);
    for (uint32_t index = 0; index < count; index++) {
        uint64_t marked = cases[index].damage.offset * DAMAGE_SHIFT;
        exit_damage_run(&cases[index].damage, &found);
        CHECK_EQ_U64(test, marked + exit_damage_judge(&cases[index].expect, &found), marked);
    }
}

const exit_damage_case *damage_first_case(damage_build_fn build) {
    return build_cases(build) > 0 ? &cases[0] : NULL;
}
