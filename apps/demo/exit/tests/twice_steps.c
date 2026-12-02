#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"
#include "apps/demo/exit/tests/twice_steps.h"

static exit_twice_findings found;

void twice_expect_middle(ctest_t *test, const exit_crash_findings *middle, bool fired) {
    CHECK(test, middle->reopened || fired);
    if (!middle->reopened) return;
    CHECK_EQ_I64(test, middle->replayed, EVREPLAY_SAME);
    CHECK_EQ_U64(test, middle->replay_states_differ, 0);
    CHECK_EQ_U64(test, middle->reopen_states_differ, 0);
}

static void every_second(ctest_t *test, uint64_t first, uint32_t *fired, uint32_t *unsound) {
    uint64_t open_steps;
    exit_twice_first(first);
    open_steps = exit_twice_open_steps();
    CHECK(test, open_steps < EXIT_SECOND_POINTS);
    for (uint64_t second = 1; second <= EXIT_SECOND_POINTS; second++) {
        exit_twice_second(second, &found);
        twice_expect_middle(test, &found.middle, found.second_fired);
        crash_expect_sound(test, &found.last);
        if (found.second_fired) (*fired)++;
        if (!exit_middle_sound(&found) || !exit_crash_sound(&found.last)) (*unsound)++;
    }
}

void twice_points(ctest_t *test, uint32_t part, uint32_t parts) {
    uint64_t steps = exit_clean_steps();
    uint64_t first_point = steps * part / parts + 1u;
    uint64_t last_point = steps * (part + 1u) / parts;
    uint32_t fired = 0;
    uint32_t unsound = 0;
    CHECK(test, steps >= 100 && steps <= 400);
    for (uint64_t first = first_point; first <= last_point; first++) every_second(test, first, &fired, &unsound);
    CHECK(test, fired > 0);
    CHECK_EQ_U64(test, unsound, 0);
}
