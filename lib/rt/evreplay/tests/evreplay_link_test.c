#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

static evreplay_report report;
static kit_model model;

static evreplay_rc replay_with(const ev_application *application) {
    evreplay_config config = evreplay_kit_config(application);
    return replay_kit_replay(&config, &report);
}

static bool two_pending(host_setup *setup) {
    kit_ask ask = kit_ask_of(7, 70, ASK_FORWARD);
    setup->group_steps = 1;
    if (!replay_kit_start() || !host_open(setup) || !host_push(&ask)) return false;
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

static bool commit_between(uint64_t first, uint64_t last) {
    rawfile_record commit;
    for (uint32_t nth = 0; kit_find_record((kit_wanted){RAWFILE_COMMIT, 0, 0, nth}, &commit); nth++) {
        if (commit.offset > first && commit.offset < last) return true;
    }
    return false;
}

static void t_origin_earlier_in_the_same_group_replays_same(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask ask = kit_ask_of(3, 30, ASK_FORWARD);
    rawfile_record received;
    setup.fault = FAULT_SAME_GROUP;
    CHECK(test, replay_kit_start());
    CHECK(test, host_open(&setup));
    CHECK(test, host_push(&ask));
    CHECK(test, host_run() != UINT32_MAX);
    host_close();
    CHECK(test, host_live_setup()->fault_fired);
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 0}, &received));
    CHECK(test, received.origin.offset < received.offset);
    CHECK(test, !commit_between(received.origin.offset, received.offset));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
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

static uint64_t count_records(kit_wanted wanted) {
    rawfile_record record;
    uint64_t count = 0;
    for (wanted.nth = 0; kit_find_record(wanted, &record); wanted.nth++) count++;
    return count;
}

static void t_route_removed_since_the_file_was_written_replays_same(ctest_t *test) {
    rawfile_record mark;
    CHECK(test, kit_clean_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 1}, &mark));
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, count_records((kit_wanted){RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 0}));
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK(test, model.book.marks >= 2);
    CHECK(test, evreplay_kit_states_match(&model));
}

static bool noted_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask noted = kit_ask_of(NOTE_KEY + 2u, 40, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup) || !host_push(&noted) || !host_run_idle()) return false;
    host_close();
    return true;
}

static bool noted_step(rawfile_record *mark, rawfile_record *reply, rawfile_record *add) {
    kit_wanted wanted = {RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 0};
    for (wanted.nth = 0; kit_find_record(wanted, mark); wanted.nth++) {
        if (!kit_record_at(mark->offset + mark->size, 0, reply, NULL) || reply->head.kind != DESK_REPLY) continue;
        return kit_record_at(reply->offset + reply->size, 0, add, NULL) && add->head.kind == FRONT_ADD;
    }
    return false;
}

static void t_a_removed_route_is_folded_with_its_step_and_counted(ctest_t *test) {
    static rawfile_record mark;
    static rawfile_record reply;
    static rawfile_record add;
    static rawfile_record onward;
    uint64_t marks;
    CHECK(test, noted_file());
    CHECK(test, noted_step(&mark, &reply, &add));
    CHECK_EQ_U64(test, reply.head.cause, mark.head.seq);
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_RECEIVED, TALLY + 1u, COUNT_ADD, 1}, &onward));
    CHECK_EQ_U64(test, onward.origin.offset, add.offset);
    marks = count_records((kit_wanted){RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 0});
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, 0);
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, marks + 2u);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK_EQ_U64(test, model.book.added, 2);
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_unrouted_is_zero_on_a_file_of_this_build(ctest_t *test) {
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, 0);
    CHECK(test, report.steps > 0);
    CHECK(test, noted_file());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, 0);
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
            {"origin_earlier_in_the_same_group_replays_same", t_origin_earlier_in_the_same_group_replays_same},
            {"stored_position_past_a_routed_record_is_link", t_stored_position_past_a_routed_record_is_link},
            {"route_removed_since_the_file_was_written_replays_same",
             t_route_removed_since_the_file_was_written_replays_same},
            {"pending_counts_routed_records_not_yet_delivered", t_pending_counts_routed_records_not_yet_delivered},
            {"a_removed_route_is_folded_with_its_step_and_counted", t_a_removed_route_is_folded_with_its_step_and_counted},
            {"unrouted_is_zero_on_a_file_of_this_build", t_unrouted_is_zero_on_a_file_of_this_build})
