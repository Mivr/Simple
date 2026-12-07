#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { PAYLOAD_AT = 48, TOTAL_AT = PAYLOAD_AT + 8 };

static evreplay_report report;

static evreplay_rc replay_with(const ev_application *application) {
    evreplay_config config = evreplay_kit_config(application);
    return replay_kit_replay(&config, &report);
}

static void t_different_reports_offset_and_byte(ctest_t *test) {
    rawfile_record input;
    rawfile_record reply;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, FRONT + 1u, FRONT_ADDED, 0}, &input));
    CHECK(test, kit_record_at(input.offset + input.size, 0, &reply, NULL));
    CHECK_EQ_U64(test, reply.head.kind, DESK_REPLY);
    CHECK_EQ_U64(test, reply.head.cause, input.head.seq);
    CHECK_EQ_I64(test, replay_with(&replay_app_skewed), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.system, FRONT);
    CHECK_EQ_U64(test, report.step_seq, input.head.seq);
    CHECK_EQ_U64(test, report.offset, reply.offset);
    CHECK_EQ_U64(test, report.byte, TOTAL_AT);
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
}

static void t_changed_output_byte_is_different_at_that_byte(ctest_t *test) {
    rawfile_record added;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, &added));
    CHECK(test, kit_seal_change(added.offset + TOTAL_AT + 2u, 0x40));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.system, TALLY);
    CHECK_EQ_U64(test, report.offset, added.offset);
    CHECK_EQ_U64(test, report.byte, TOTAL_AT + 2u);
    CHECK_EQ_U64(test, report.step_seq, added.head.seq - 1u);
}

static bool cut_file(bool keep_rest, uint64_t *input_offset) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask first = kit_ask_of(11, 20, ASK_FORWARD);
    kit_ask cut = kit_ask_of(12, 30, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup) || !host_push(&first) || !host_run_idle()) return false;
    *input_offset = host_synced_end();
    return host_cut_step(&cut, keep_rest);
}

static void t_step_crossing_into_another_group_is_different(ctest_t *test) {
    uint64_t input_offset = 0;
    rawfile_record input;
    rawfile_record next;
    CHECK(test, cut_file(true, &input_offset));
    host_close();
    CHECK(test, kit_record_at(input_offset, 0, &input, NULL));
    CHECK(test, kit_record_at(input.offset + input.size + RAWFILE_COMMIT_BYTES, 0, &next, NULL));
    CHECK_EQ_U64(test, next.head.cause, input.head.seq);
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, next.offset);
    CHECK_EQ_U64(test, report.byte, 0);
    CHECK_EQ_U64(test, report.system, FRONT);
    CHECK_EQ_U64(test, report.step_seq, input.head.seq);
}

static void t_step_unfinished_at_the_end_is_different(ctest_t *test) {
    uint64_t input_offset = 0;
    rawfile_record input;
    CHECK(test, cut_file(false, &input_offset));
    host_close();
    CHECK(test, kit_record_at(input_offset, 0, &input, NULL));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_DIFFERENT);
    CHECK_EQ_U64(test, report.offset, input.offset + input.size);
    CHECK_EQ_U64(test, report.byte, 0);
    CHECK_EQ_U64(test, report.system, FRONT);
    CHECK_EQ_U64(test, report.step_seq, input.head.seq);
}

CTEST_SUITE("evreplay_diff", {"different_reports_offset_and_byte", t_different_reports_offset_and_byte},
            {"changed_output_byte_is_different_at_that_byte", t_changed_output_byte_is_different_at_that_byte},
            {"step_crossing_into_another_group_is_different", t_step_crossing_into_another_group_is_different},
            {"step_unfinished_at_the_end_is_different", t_step_unfinished_at_the_end_is_different})
