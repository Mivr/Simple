#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_host.h"

enum { EXPECT_STEPS = 4, EXPECT_FILE_STEPS = 13 };

static evreplay_report report;
static kit_model model;

static bool deliver_mark(void) {
    evlink_delivery delivery;
    rawfile_origin origin;
    unsigned char payload[KIT_PAYLOAD_MAX];
    evstep_input input = {FRONT, true, &origin, {0, 0, 0, 0, 0, 0}, payload};
    if (evlink_peek(host_links(), FRONT, &delivery) != EVLINK_OK) return false;
    origin = (rawfile_origin){delivery.record.system, delivery.record.head.seq, delivery.record.offset, 0};
    memcpy(payload, delivery.record.payload, delivery.record.head.len);
    input.head = (ev_head){delivery.record.head.len, delivery.kind, 0, host.next_seq[FRONT], 0,
                           delivery.record.head.time_us};
    if (!host_step(&input)) return false;
    evlink_take(host_links(), FRONT);
    return true;
}

static bool refuse_ask(void) {
    unsigned char payload[KIT_PAYLOAD_MAX];
    desk_ask fixed = {77, 7, ASK_REFUSE, 0};
    evstep_input input = {FRONT, false, NULL, {sizeof fixed, DESK_ASK, 0, 0, 0, 0}, payload};
    memcpy(payload, &fixed, sizeof fixed);
    input.head.seq = host.next_seq[FRONT];
    input.head.time_us = host_clock();
    return host_step(&input);
}

static bool one_group(bool refused_first) {
    host_setup setup = kit_setup(&replay_app);
    if (!replay_kit_start() || !host_open(&setup)) return false;
    if (refused_first && (!refuse_ask() || !deliver_mark())) return false;
    if (!refused_first && (!deliver_mark() || !refuse_ask())) return false;
    if (!host_commit()) return false;
    host_close();
    return true;
}

static evreplay_rc replay_with(const ev_application *application) {
    evreplay_config config = evreplay_kit_config(application);
    return replay_kit_replay(&config, &report);
}

static bool noted_group(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask refused = kit_ask_of(1, 10, ASK_REFUSE);
    kit_ask noted = kit_ask_of(NOTE_KEY + 2u, 40, ASK_FORWARD);
    kit_ask plain = kit_ask_of(2, 20, ASK_FORWARD);
    if (!replay_kit_start() || !host_open(&setup)) return false;
    if (!host_push(&refused) || !host_push(&noted) || !host_push(&plain)) return false;
    if (!host_run_idle()) return false;
    host_close();
    return true;
}

static uint64_t marks_received(void) {
    rawfile_record record;
    kit_wanted wanted = {RAWFILE_RECEIVED, FRONT + 1u, FRONT_MARK, 0};
    uint64_t count = 0;
    for (; kit_find_record(wanted, &record); wanted.nth++) count++;
    return count;
}

static void check_order(ctest_t *test, bool refused_first) {
    CHECK(test, one_group(refused_first));
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, EXPECT_STEPS);
    CHECK_EQ_U64(test, report.unrouted, 0);
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, EXPECT_STEPS);
    CHECK_EQ_U64(test, report.unrouted, 1);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK_EQ_U64(test, model.book.refused, 1);
    CHECK(test, evreplay_kit_states_match(&model));
}

static void t_a_refused_step_then_a_removed_route_record_in_one_group(ctest_t *test) {
    check_order(test, true);
}

static void t_a_removed_route_record_then_a_refused_step_in_one_group(ctest_t *test) {
    check_order(test, false);
}

static void t_a_refused_and_a_removed_routes_step_in_one_file_as_before(ctest_t *test) {
    CHECK(test, noted_group());
    CHECK_EQ_I64(test, replay_with(&replay_app), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, 0);
    CHECK_EQ_I64(test, replay_with(&replay_app_unmarked), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.steps, EXPECT_FILE_STEPS);
    CHECK_EQ_U64(test, report.unrouted, marks_received() + 2u);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, kit_model_fold(&model));
    CHECK_EQ_U64(test, model.book.refused, 1);
    CHECK_EQ_U64(test, model.book.added, 3);
    CHECK(test, evreplay_kit_states_match(&model));
}

CTEST_SUITE("evreplay_unrouted",
            {"a_refused_step_then_a_removed_route_record_in_one_group",
             t_a_refused_step_then_a_removed_route_record_in_one_group},
            {"a_removed_route_record_then_a_refused_step_in_one_group",
             t_a_removed_route_record_then_a_refused_step_in_one_group},
            {"a_refused_and_a_removed_routes_step_in_one_file_as_before",
             t_a_refused_and_a_removed_routes_step_in_one_file_as_before})
