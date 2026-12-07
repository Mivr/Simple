#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { WARM = BENCH_NOW + 10, ASKED = WARM + 5, HEAD_TAG = 7, NEW_PARTY = 6, SPAN = 3600 };

static bool waiting_change(void) {
    if (!d1_sync_scene_open() || !d1_sync_bench_event(BENCH_EVENT_TAG)) return false;
    scene_run(BENCH_NOW, WARM, NULL);
    if (scene_count() != 5) return false;
    scene_run(WARM, ASKED, NULL);
    return bench_request_party(HEAD_TAG, 1, NEW_PARTY);
}

static uint32_t pushes(void) {
    return scene_between(D1_OP_PUSH, ASKED, ASKED + SPAN);
}

static const scene_call *push_call(uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; scene_nth_from(ASKED, index) != NULL; index++) {
        const scene_call *call = scene_nth_from(ASKED, index);
        if (call->operation == D1_OP_PUSH && seen++ == nth) return call;
    }
    return NULL;
}

static int64_t push_at(uint32_t nth) {
    const scene_call *call = push_call(nth);
    return call == NULL ? 0 : call->at_utc;
}

static uint8_t push_rounds(uint32_t nth) {
    d1_arg_change arg;
    const scene_call *call = push_call(nth);
    if (call == NULL) return UINT8_MAX;
    memcpy(&arg, call->arg, sizeof arg);
    return arg.rounds;
}

static d1_arg_change change_of(uint32_t nth) {
    d1_arg_change arg;
    memset(&arg, 0, sizeof arg);
    if (scene_nth_from(ASKED, nth) != NULL) memcpy(&arg, scene_nth_from(ASKED, nth)->arg, sizeof arg);
    return arg;
}

static bool settled(void) {
    outside_venue_outbound head;
    return !outside_venue_next_outbound(bench_venue(), &head) && scene_state()->push_change == 0;
}

static void t_a_waiting_change_is_checked_then_written_at_once(ctest_t *test) {
    CHECK(test, waiting_change());
    scene_run(ASKED, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED, 0), D1_OP_CHECK);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED, 1), D1_OP_PUSH);
    CHECK_EQ_I64(test, scene_nth_from(ASKED, 1)->at_utc, ASKED + 1);
    CHECK_EQ_U64(test, change_of(1).party, NEW_PARTY);
    CHECK_EQ_U64(test, change_of(1).change, 1);
    CHECK_EQ_U64(test, pushes(), 1);
    CHECK_EQ_U64(test, scene_between(D1_OP_CHECK, ASKED, ASKED + SPAN), 1);
    CHECK(test, settled());
}

static void t_a_check_that_finds_the_change_applied_writes_nothing(ctest_t *test) {
    CHECK(test, waiting_change());
    scene_world()->applied_change = 1;
    scene_run(ASKED, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED, 0), D1_OP_CHECK);
    CHECK_EQ_U64(test, pushes(), 0);
    CHECK(test, settled());
}

static void t_a_write_that_times_out_is_retried_with_growing_waits(ctest_t *test) {
    CHECK(test, waiting_change());
    scene_world()->timeouts_that_fail = 3;
    scene_run(ASKED, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, pushes(), 4);
    CHECK_EQ_I64(test, push_at(1) - push_at(0), D1_SYNC_RETRY_FIRST_S + 2);
    CHECK_EQ_I64(test, push_at(2) - push_at(1), 2 * D1_SYNC_RETRY_FIRST_S + 2);
    CHECK_EQ_I64(test, push_at(3) - push_at(2), 4 * D1_SYNC_RETRY_FIRST_S + 2);
    CHECK_EQ_U64(test, scene_state()->streak, 0);
    CHECK(test, settled());
}

static void t_the_wait_between_failed_writes_stops_at_fifteen_minutes(ctest_t *test) {
    CHECK(test, waiting_change());
    scene_world()->timeouts_that_fail = 6;
    scene_run(ASKED, ASKED + 2 * SPAN, NULL);
    CHECK_EQ_I64(test, push_at(4) - push_at(3), 8 * D1_SYNC_RETRY_FIRST_S + 2);
    CHECK_EQ_I64(test, push_at(5) - push_at(4), D1_SYNC_RETRY_MAX_S + 2);
    CHECK_EQ_I64(test, push_at(6) - push_at(5), D1_SYNC_RETRY_MAX_S + 2);
    CHECK(test, settled());
}

static void t_a_write_that_landed_despite_the_timeout_is_not_sent_again(ctest_t *test) {
    CHECK(test, waiting_change());
    scene_world()->timeouts_that_land = 1;
    scene_run(ASKED, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, pushes(), 1);
    CHECK_EQ_U64(test, scene_between(D1_OP_CHECK, ASKED, ASKED + SPAN), 2);
    CHECK(test, settled());
}

static void t_an_unsure_write_is_checked_before_a_second_write(ctest_t *test) {
    CHECK(test, waiting_change());
    scene_world()->unsure_writes = 1;
    scene_run(ASKED, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED, 0), D1_OP_CHECK);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED, 1), D1_OP_PUSH);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED, 2), D1_OP_CHECK);
    CHECK_EQ_I64(test, scene_nth_from(ASKED, 2)->at_utc, ASKED + 2);
    CHECK_EQ_U64(test, change_of(2).rounds, 1);
    CHECK_EQ_U64(test, pushes(), 2);
    CHECK_EQ_U64(test, push_rounds(0), 0);
    CHECK_EQ_U64(test, push_rounds(1), 1);
    CHECK_EQ_I64(test, push_at(1) - push_at(0), D1_SYNC_RETRY_FIRST_S + 2);
    CHECK(test, settled());
}

static void t_two_changes_on_one_reservation_are_written_in_order(ctest_t *test) {
    CHECK(test, waiting_change() && bench_request_party(HEAD_TAG, 2, NEW_PARTY - 1));
    scene_run(ASKED, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, pushes(), 2);
    CHECK_EQ_U64(test, change_of(1).change, 1);
    CHECK_EQ_U64(test, change_of(3).change, 2);
    CHECK_EQ_U64(test, change_of(3).party, NEW_PARTY - 1);
    CHECK(test, settled());
}

static uint16_t change_operation(int64_t from_s, uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; scene_nth_from(from_s, index) != NULL; index++) {
        uint16_t operation = d1_sync_scene_op_from(from_s, index);
        if ((operation == D1_OP_CHECK || operation == D1_OP_PUSH) && seen++ == nth) return operation;
    }
    return D1_SYNC_OPERATION_NONE;
}

static void t_a_restart_checks_the_row_before_writing_again(ctest_t *test) {
    ev_started restart;
    memset(&restart, 0, sizeof restart);
    CHECK(test, waiting_change());
    d1_sync_scene_tick(ASKED, 0, NULL);
    CHECK_EQ_U64(test, scene_state()->push_phase, D1_SYNC_PHASE_PUSH);
    scene_fold(&ev_rt_started_entry, &restart, ASKED);
    CHECK_EQ_U64(test, scene_state()->push_change, 0);
    scene_run(ASKED + 1, ASKED + SPAN, NULL);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(ASKED + 1, 0), D1_OP_RESV_CHANGED);
    CHECK_EQ_U64(test, change_operation(ASKED + 1, 0), D1_OP_CHECK);
    CHECK_EQ_U64(test, change_operation(ASKED + 1, 1), D1_OP_PUSH);
    CHECK_EQ_U64(test, pushes(), 1);
    CHECK(test, settled());
}

CTEST_SUITE("d1_sync_scene_push",
            {"a_waiting_change_is_checked_then_written_at_once", t_a_waiting_change_is_checked_then_written_at_once},
            {"a_check_that_finds_the_change_applied_writes_nothing",
             t_a_check_that_finds_the_change_applied_writes_nothing},
            {"a_write_that_times_out_is_retried_with_growing_waits",
             t_a_write_that_times_out_is_retried_with_growing_waits},
            {"the_wait_between_failed_writes_stops_at_fifteen_minutes",
             t_the_wait_between_failed_writes_stops_at_fifteen_minutes},
            {"a_write_that_landed_despite_the_timeout_is_not_sent_again",
             t_a_write_that_landed_despite_the_timeout_is_not_sent_again},
            {"an_unsure_write_is_checked_before_a_second_write", t_an_unsure_write_is_checked_before_a_second_write},
            {"two_changes_on_one_reservation_are_written_in_order",
             t_two_changes_on_one_reservation_are_written_in_order},
            {"a_restart_checks_the_row_before_writing_again", t_a_restart_checks_the_row_before_writing_again})
