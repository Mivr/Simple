#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { UNKNOWN_OUTCOME = OUTCALL_OUTCOME_LOST + 1, UNKNOWN_VERDICT = 200, HEAD_TAG = 3 };

static d1_sync_sync before;

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static bool start(uint16_t operation) {
    d1_arg_change change = bench_change_arg(BENCH_CHANGE, 0);
    d1_arg_page page = bench_page_arg(0, D1_PAGE_GAPS_OK);
    if (operation == D1_OP_CHECK || operation == D1_OP_PUSH) return bench_open_call(operation, &change);
    return bench_open_call(operation, &page);
}

static evtest_rc answer(uint8_t outcome, uint8_t verdict) {
    d1_done_page done = bench_page_done(verdict, 1, 1);
    return d1_sync_bench_answer(outcome, &done);
}

static uint32_t react_done(const outcall_done *done, bool stored) {
    if (d1_sync_bench_deliver(D1_OUTCALL_DONE, done, sizeof *done, stored) != EVTEST_OK) return UINT32_MAX;
    return d1_sync_bench_outputs();
}

static void t_starts_empty(ctest_t *test) {
    static const d1_sync_sync empty;
    static d1_sync_sync woken;
    woken.wake_s = 1;
    CHECK(test, d1_sync_bench_reset());
    CHECK(test, memcmp(state(), &empty, sizeof empty) == 0);
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    CHECK(test, memcmp(state(), &woken, sizeof woken) == 0);
    CHECK(test, d1_sync_bench_quiet() && d1_sync_bench_run_wanted(SYNC_ADAPTER_D1));
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    CHECK(test, memcmp(state(), &woken, sizeof woken) == 0);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_PUSH));
    before = *state();
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_OP_PUSH);
    CHECK_EQ_U64(test, state()->call, before.call);
    CHECK(test, memcmp(state()->arg, before.arg, sizeof before.arg) == 0);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_CALL], D1_SYNC_GIVE_UP_S);
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, D1_DONE_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->streak, 1);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_EVENTS));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_LOST, D1_DONE_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_FIRST_S);
    CHECK(test, start(D1_OP_SERIES));
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_I64(test, d1_sync_bench_tick_deliver(D1_SYNC_GIVE_UP_S - 2u), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, d1_sync_bench_tick_deliver(D1_SYNC_GIVE_UP_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, d1_sync_bench_output_kind(0), D1_ENDED);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    outcall_done late;
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_RESV_ALL));
    late = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_LOST, D1_DONE_NONE), EVTEST_OK);
    before = *state();
    CHECK_EQ_I64(test, d1_sync_bench_step(D1_OUTCALL_DONE, &late, sizeof late, false), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK(test, memcmp(state(), &before, sizeof before) == 0);
}

static void t_a_want_queued_at_a_restart_is_matched_to_its_done(ctest_t *test) {
    d1_started started;
    d1_done_changed done = bench_changed_done(2, 7000, 4);
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_tick(0));
    started = d1_sync_bench_chosen();
    CHECK_EQ_U64(test, started.operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_I64(test, d1_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->call, started.call);
    CHECK_EQ_U64(test, state()->operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->configured, 1);
    CHECK_EQ_I64(test, state()->cursor_ms, 7000);
}

static void t_an_unknown_effect_is_never_repeated_on_its_own(ctest_t *test) {
    d1_arg_change arg;
    outside_venue_outbound head;
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_event(BENCH_EVENT_TAG) && d1_sync_bench_mirror(HEAD_TAG, BENCH_NOW - 900, 2));
    CHECK(test, bench_request_party(HEAD_TAG, 1, 4) && d1_sync_bench_quiet());
    CHECK(test, outside_venue_next_outbound(bench_venue(), &head));
    CHECK(test, d1_sync_change_arg(&head, 0, &arg) && bench_open_call(D1_OP_PUSH, &arg));
    CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_UNKNOWN, NULL), EVTEST_OK);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_I64(test, d1_sync_bench_tick_deliver(D1_SYNC_RETRY_FIRST_S - 2u), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, d1_sync_bench_tick_deliver(D1_SYNC_RETRY_FIRST_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_chosen().operation, D1_OP_CHECK);
}

static void t_a_request_delivered_again_is_handled_as_unknown(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_EVENTS));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, D1_DONE_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->streak, 1);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_FIRST_S);
    CHECK_EQ_U64(test, state()->stream[D1_SYNC_STREAM_EVENTS].going, D1_SYNC_GOING_NO);
    CHECK(test, start(D1_OP_CHECK));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, D1_DONE_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->streak, 2);
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
}

static void t_an_outcome_this_module_does_not_know_is_handled_as_unknown(ctest_t *test) {
    outcall_done done;
    d1_ended ended;
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_PUSH));
    done = d1_sync_bench_outcall_done(UNKNOWN_OUTCOME, NULL);
    CHECK_EQ_U64(test, react_done(&done, true), 1);
    CHECK(test, d1_sync_bench_output(D1_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_I64(test, d1_sync_bench_step(D1_OUTCALL_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->streak, 1);
    ended.outcome = UNKNOWN_OUTCOME;
    CHECK(test, start(D1_OP_PUSH));
    ended.call = state()->call;
    CHECK_EQ_I64(test, d1_sync_bench_fold(D1_ENDED, &ended, sizeof ended, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->streak, 2);
}

static void t_a_reply_this_module_does_not_know_still_ends_the_call(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_SERIES));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_OK, UNKNOWN_VERDICT), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->streak, 1);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    outcall_done done;
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_EVENTS));
    done = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, d1_sync_bench_step(D1_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    outcall_done done;
    CHECK(test, d1_sync_bench_reset());
    done = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    done.call = 5;
    done.operation = D1_OP_EVENTS;
    CHECK_EQ_U64(test, react_done(&done, false), 0);
    CHECK(test, start(D1_OP_EVENTS));
    done.call = state()->call + 7u;
    CHECK_EQ_U64(test, react_done(&done, false), 0);
    done.call = state()->call;
    done.operation = D1_OP_SERIES;
    CHECK_EQ_U64(test, react_done(&done, false), 0);
    done.operation = D1_OP_EVENTS;
    done.service = D1_SYNC_SERVICE + 1u;
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    outcall_done done;
    d1_ended ended;
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_EVENTS));
    done = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    ended = d1_sync_bench_ending(OUTCALL_OUTCOME_OK, HTTP_OK, 0, NULL);
    CHECK_EQ_I64(test, d1_sync_bench_fold(D1_ENDED, &ended, sizeof ended, true), EVTEST_OK);
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    outcall_done done;
    d1_ended ended;
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_EVENTS));
    done = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    done.http_status = 503;
    done.retry_after_s = 77;
    done.commands = 3;
    CHECK_EQ_U64(test, react_done(&done, false), 1);
    CHECK(test, d1_sync_bench_output(D1_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, state()->call);
    CHECK_EQ_U64(test, ended.operation, D1_OP_EVENTS);
    CHECK_EQ_U64(test, ended.http_status, 503);
    CHECK_EQ_U64(test, ended.retry_after_s, 77);
    CHECK_EQ_U64(test, ended.commands, 3);
    done.http_status = 999;
    done.retry_after_s = UINT32_MAX;
    CHECK_EQ_U64(test, react_done(&done, true), 1);
    CHECK(test, d1_sync_bench_output(D1_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.http_status, 0);
    CHECK_EQ_U64(test, ended.retry_after_s, OUTCALL_RETRY_AFTER_MAX);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    clock_tick tick = {.missed = 0};
    outcall_done done;
    CHECK(test, d1_sync_bench_reset());
    before = *state();
    d1_sync_bench_refusing(true);
    CHECK_EQ_I64(test, d1_sync_bench_kit_step(D1_CLOCK_TICK, &tick, sizeof tick), EVTEST_REFUSED);
    CHECK(test, memcmp(state(), &before, sizeof before) == 0);
    d1_sync_bench_refusing(false);
    CHECK_EQ_I64(test, d1_sync_bench_kit_step(D1_CLOCK_TICK, &tick, sizeof tick), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_OP_RESV_CHANGED);
    done = d1_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    d1_sync_bench_refusing(true);
    CHECK_EQ_I64(test, d1_sync_bench_kit_step(D1_OUTCALL_DONE, &done, sizeof done), EVTEST_REFUSED);
    CHECK_EQ_U64(test, state()->operation, D1_OP_RESV_CHANGED);
    d1_sync_bench_refusing(false);
    CHECK_EQ_I64(test, d1_sync_bench_kit_step(D1_OUTCALL_DONE, &done, sizeof done), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
}

CTEST_SUITE("d1_sync_conversation", {"starts_empty", t_starts_empty},
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"a_want_queued_at_a_restart_is_matched_to_its_done", t_a_want_queued_at_a_restart_is_matched_to_its_done},
            {"an_unknown_effect_is_never_repeated_on_its_own", t_an_unknown_effect_is_never_repeated_on_its_own},
            {"a_request_delivered_again_is_handled_as_unknown", t_a_request_delivered_again_is_handled_as_unknown},
            {"an_outcome_this_module_does_not_know_is_handled_as_unknown",
             t_an_outcome_this_module_does_not_know_is_handled_as_unknown},
            {"a_reply_this_module_does_not_know_still_ends_the_call",
             t_a_reply_this_module_does_not_know_still_ends_the_call},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open})
