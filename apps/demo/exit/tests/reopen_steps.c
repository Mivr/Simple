#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"
#include "apps/demo/exit/tests/reopen_steps.h"
#include "apps/demo/exit/tests/twice_steps.h"

static exit_reopen_findings found;

void reopen_expect_sound(ctest_t *test, const exit_reopen_findings *reopen) {
    uint32_t stand_ins = 0;
    twice_expect_middle(test, &reopen->middle, reopen->second_fired);
    crash_expect_sound(test, &reopen->last);
    CHECK_EQ_U64(test, crash_stand_ins_early(exit_walk(), &stand_ins), 0);
    CHECK_EQ_U64(test, reopen->middle_stored <= reopen->middle_pushed, 1);
}

void reopen_points(ctest_t *test, exit_first_end end) {
    uint64_t steps;
    uint32_t settled = 0;
    exit_reopen_first(end);
    steps = exit_reopen_steps();
    CHECK(test, steps >= 8 && steps <= 200);
    for (uint64_t second = 1; second <= steps; second++) {
        exit_reopen(second, &found);
        CHECK(test, found.second_fired);
        reopen_expect_sound(test, &found);
        if (exit_limit_applies(&found)) continue;
        CHECK_EQ_U64(test, found.unsettled, 0);
        settled++;
    }
    CHECK(test, settled > 0);
}

void reopen_limit_points(ctest_t *test, exit_first_end end) {
    uint64_t steps;
    uint32_t limits = 0;
    exit_reopen_first(end);
    steps = exit_reopen_steps();
    for (uint64_t second = 1; second <= steps; second++) {
        exit_reopen(second, &found);
        if (!exit_limit_applies(&found)) continue;
        limits++;
        CHECK(test, found.unsettled > 0);
        CHECK_EQ_U64(test, found.unsettled, found.middle_pushed - found.middle_stored);
        CHECK_EQ_U64(test, found.last.redelivered, 0);
        CHECK(test, exit_crash_sound(&found.last));
    }
    CHECK(test, limits > 0);
}

static void expect_death_sound(ctest_t *test, const exit_reopen_findings *death) {
    CHECK(test, death->second_fired);
    CHECK(test, !death->middle.reopened);
    CHECK_EQ_U64(test, death->fsyncs_after_death, 0);
    CHECK_EQ_U64(test, death->middle_wrong, 0);
    CHECK_EQ_U64(test, death->last_redelivery_wrong, 0);
    CHECK_EQ_U64(test, death->unsettled, 0);
    reopen_expect_sound(test, death);
}

void redelivery_death_points(ctest_t *test, uint32_t part, uint32_t parts) {
    uint64_t steps = exit_clean_steps() + 1u;
    uint64_t first_point = steps * part / parts;
    uint64_t last_point = steps * (part + 1u) / parts;
    uint32_t deaths = 0;
    for (uint64_t first = first_point; first < last_point; first++) {
        uint32_t points = exit_redelivery_points(first);
        for (uint32_t point = 1; point <= points; point++) {
            exit_redelivery_death(point, EXIT_DIE_BEFORE_DELIVERY, &found);
            expect_death_sound(test, &found);
            exit_redelivery_death(point, EXIT_DIE_AFTER_PUSH, &found);
            expect_death_sound(test, &found);
            deaths += 2u;
        }
    }
    CHECK(test, deaths > 0);
}
