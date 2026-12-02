#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

static evreplay_report report;
static kit_model model;

static evreplay_rc replay_with(const ev_application *application) {
    evreplay_config config = kit_config(application);
    return kit_replay(&config, &report);
}

static bool two_pending(host_setup *setup) {
    kit_ask ask = kit_ask_of(7, 70, ASK_FORWARD);
    setup->group_steps = 1;
    if (!kit_start() || !host_open(setup) || !host_push(&ask)) return false;
    if (host_run() != 1 || host_run() != 1) return false;
    host_close();
    return true;
}

static bool faulty_file(host_fault fault) {
    host_setup setup = kit_setup(&replay_app);
    if (!two_pending(&setup)) return false;
    setup.group_steps = 4;
    setup.fault = fault;
    if (!host_open(&setup) || !host_run_idle()) return false;
    host_close();
    return host_live_setup()->fault_fired;
}

static void check_mismatch(ctest_t *test, host_fault fault, uint16_t system) {
    CHECK(test, faulty_file(fault));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_LINK);
    CHECK_EQ_I64(test, report.links, EVLINK_MISMATCH);
    CHECK_EQ_U64(test, report.system, system);
}

static void t_duplicate_delivery_is_link(ctest_t *test) {
    check_mismatch(test, FAULT_DUPLICATE, FRONT);
}

static void t_skipped_delivery_is_link(ctest_t *test) {
    check_mismatch(test, FAULT_SKIP, FRONT);
}

static void t_changed_payload_is_link(ctest_t *test) {
    check_mismatch(test, FAULT_PAYLOAD, FRONT);
}

static void t_changed_time_is_link(ctest_t *test) {
    check_mismatch(test, FAULT_TIME, FRONT);
}

static void t_changed_kind_is_link(ctest_t *test) {
    check_mismatch(test, FAULT_KIND, FRONT);
}

static void t_wrong_origin_is_link(ctest_t *test) {
    check_mismatch(test, FAULT_ORIGIN, FRONT);
}

static void t_origin_in_the_same_group_is_link(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask ask = kit_ask_of(3, 30, ASK_FORWARD);
    rawfile_record received;
    setup.fault = FAULT_SAME_GROUP;
    CHECK(test, kit_start());
    CHECK(test, host_open(&setup));
    CHECK(test, host_push(&ask));
    CHECK(test, host_run() != UINT32_MAX);
    host_close();
    CHECK(test, host_live_setup()->fault_fired);
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 0}, &received));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_LINK);
    CHECK_EQ_I64(test, report.links, EVLINK_MISMATCH);
    CHECK_EQ_U64(test, report.offset, received.offset);
}

static void t_stored_position_past_a_routed_record_is_link(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    rawfile_record open;
    CHECK(test, two_pending(&setup));
    CHECK(test, host_open_skipping(&setup, FRONT));
    host_close();
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_OPEN, 0, 0, 1}, &open));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_LINK);
    CHECK_EQ_I64(test, report.links, EVLINK_SKIPPED);
    CHECK_EQ_U64(test, report.offset, open.offset);
}

static void t_route_removed_since_the_file_was_written_replays_same(ctest_t *test) {
    rawfile_record mark;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 1}, &mark));
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, model.book.marks >= 2);
    CHECK(test, kit_states_match(&model));
}

static void t_pending_counts_routed_records_not_yet_delivered(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    CHECK(test, two_pending(&setup));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.pending, 2);
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.pending, 0);
}

CTEST_SUITE("evreplay_link", {"duplicate_delivery_is_link", t_duplicate_delivery_is_link},
            {"skipped_delivery_is_link", t_skipped_delivery_is_link},
            {"changed_payload_is_link", t_changed_payload_is_link},
            {"changed_time_is_link", t_changed_time_is_link}, {"changed_kind_is_link", t_changed_kind_is_link},
            {"wrong_origin_is_link", t_wrong_origin_is_link},
            {"origin_in_the_same_group_is_link", t_origin_in_the_same_group_is_link},
            {"stored_position_past_a_routed_record_is_link", t_stored_position_past_a_routed_record_is_link},
            {"route_removed_since_the_file_was_written_replays_same",
             t_route_removed_since_the_file_was_written_replays_same},
            {"pending_counts_routed_records_not_yet_delivered", t_pending_counts_routed_records_not_yet_delivered})
