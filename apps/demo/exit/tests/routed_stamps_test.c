#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

static uint32_t answers_after_their_ask_group(uint32_t count) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        desk_answer answer = exit_answer_payload(record);
        uint32_t root;
        if (record->type != RAWFILE_EVENT || record->kind != DESK_ANSWER) continue;
        if (answer.outcome < DESK_OUTCOME_ADDED || answer.outcome > DESK_OUTCOME_UNKNOWN) continue;
        root = exit_root_ask(count, DEMO_KIOSK, record->seq);
        if (root != EXIT_NOT_FOUND && exit_records[root].group < record->group) found++;
    }
    return found;
}

static void t_routed_steps_carry_the_origin_stamp(ctest_t *test) {
    exit_stamp_check stamps;
    evreplay_report report;
    uint32_t count;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    exit_check_stamps(count, &stamps);
    CHECK(test, stamps.routed_steps > 0);
    CHECK_EQ_U64(test, stamps.stamp_mismatches, 0);
    CHECK(test, stamps.answers_checked > 0);
    CHECK_EQ_U64(test, stamps.answer_stamp_mismatches, 0);
    CHECK_EQ_U64(test, answers_after_their_ask_group(count), stamps.answers_checked);
    CHECK(test, stamps.kiosk_stamp_drops > 0);
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_SAME);
}

static void t_routed_stamp_check_changed_stamp_is_caught(ctest_t *test) {
    exit_stamp_check stamps;
    uint32_t count;
    uint32_t changed = EXIT_NOT_FOUND;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    count = exit_walk();
    for (uint32_t index = 0; index < count && changed == EXIT_NOT_FOUND; index++) {
        if (exit_records[index].type == RAWFILE_RECEIVED && exit_records[index].system == DEMO_TALLY) changed = index;
    }
    CHECK(test, changed != EXIT_NOT_FOUND);
    exit_records[changed].time_us += 1;
    exit_check_stamps(count, &stamps);
    CHECK(test, stamps.stamp_mismatches >= 1);
}

CTEST_SUITE("routed_stamps", {"routed_steps_carry_the_origin_stamp", t_routed_steps_carry_the_origin_stamp},
            {"routed_stamp_check_changed_stamp_is_caught", t_routed_stamp_check_changed_stamp_is_caught})
