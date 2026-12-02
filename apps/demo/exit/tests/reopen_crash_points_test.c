#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/reopen_steps.h"

enum { LAST_STEP_OF_THE_SECOND_PROCESS = 20 };

static exit_reopen_findings found;

static void t_crash_during_reopen_recovers(ctest_t *test) {
    reopen_points(test, EXIT_FIRST_CLEAN);
    reopen_points(test, EXIT_FIRST_TORN);
}

static uint32_t first_stand_in(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        bool ask = record->type == RAWFILE_EVENT && record->system == DEMO_KIOSK && record->kind == DESK_ASK;
        if (ask && exit_ask_payload(record).request >= EXIT_STAND_IN_BASE) return index;
    }
    return EXIT_NOT_FOUND;
}

static void t_reopen_crash_check_dropped_unknown_outcome_is_caught(ctest_t *test) {
    uint32_t count;
    uint32_t stand_in;
    exit_reopen_first(EXIT_FIRST_CLEAN);
    exit_reopen(LAST_STEP_OF_THE_SECOND_PROCESS, &found);
    CHECK(test, found.second_fired);
    CHECK(test, !exit_limit_applies(&found));
    count = exit_walk();
    CHECK_EQ_U64(test, exit_unsettled(count), 0);
    stand_in = first_stand_in(count);
    CHECK(test, stand_in != EXIT_NOT_FOUND);
    exit_records[stand_in].type = RAWFILE_OPEN;
    CHECK_EQ_U64(test, exit_unsettled(count), 1);
}

CTEST_SUITE("reopen_crash_points", {"crash_during_reopen_recovers", t_crash_during_reopen_recovers},
            {"reopen_crash_check_dropped_unknown_outcome_is_caught", t_reopen_crash_check_dropped_unknown_outcome_is_caught})
