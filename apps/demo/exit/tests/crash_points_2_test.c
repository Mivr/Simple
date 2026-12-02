#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"

static exit_states host_states;
static exit_states folded;

static void t_crash_at_every_write_point_recovers(ctest_t *test) {
    crash_points(test, 1u, 2u);
}

static void t_crash_check_state_with_a_record_dropped_is_caught(ctest_t *test) {
    uint32_t count;
    uint32_t dropped = EXIT_NOT_FOUND;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    CHECK(test, exit_host_states(&exit_host, &host_states));
    exit_fold(count, &folded);
    CHECK_EQ_U64(test, exit_states_differ(&host_states, &folded), 0);
    for (uint32_t index = 0; index < count && dropped == EXIT_NOT_FOUND; index++) {
        if (exit_records[index].system == DEMO_TALLY && exit_records[index].kind == COUNTS_ADDED) dropped = index;
    }
    CHECK(test, dropped != EXIT_NOT_FOUND);
    exit_records[dropped].type = RAWFILE_OPEN;
    exit_fold(count, &folded);
    CHECK_EQ_U64(test, exit_states_differ(&host_states, &folded), 8u);
}

CTEST_SUITE("crash_points_2", {"crash_at_every_write_point_recovers", t_crash_at_every_write_point_recovers},
            {"crash_check_state_with_a_record_dropped_is_caught", t_crash_check_state_with_a_record_dropped_is_caught})
