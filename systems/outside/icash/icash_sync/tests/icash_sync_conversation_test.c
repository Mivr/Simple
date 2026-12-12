#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { UNKNOWN_OUTCOME = OUTCALL_OUTCOME_LOST + 1, UNKNOWN_ANSWER = 200 };

static icash_sync_sync before;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static bool start(uint16_t operation) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = BENCH_CHANGE;
    arg.rev = BENCH_REV;
    return bench_in_flight(operation, &arg);
}

static evtest_rc answer(uint8_t outcome, uint8_t answer_code) {
    icash_done done = bench_done(answer_code, ICASH_DONE_END, 0);
    return icash_sync_bench_answer(outcome, &done);
}

static uint32_t react_done(const outcall_done *done, bool stored) {
    if (bench_deliver(ICASH_OUTCALL_DONE, done, sizeof *done, stored) != EVTEST_OK) return UINT32_MAX;
    return icash_sync_bench_outputs();
}

static void t_starts_empty(ctest_t *test) {
    static const icash_sync_sync empty;
    static icash_sync_sync woken;
    woken.wake_s = 1;
    CHECK(test, bench_reset());
    CHECK_EQ_MEM(test, state(), sizeof empty, &empty, sizeof empty);
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof woken, &woken, sizeof woken);
    CHECK(test, bench_quiet() && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof woken, &woken, sizeof woken);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ADD));
    before = *state();
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, ICASH_OP_ADD);
    CHECK_EQ_U64(test, state()->call, before.call);
    CHECK_EQ_MEM(test, &state()->arg, sizeof before.arg, &before.arg, sizeof before.arg);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CALL], ICASH_SYNC_GIVE_UP_S);
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, state()->pull_before_push, 1);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_LOST, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_BASE_S);
    CHECK(test, start(ICASH_OP_UPDATE));
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_I64(test, bench_tick_deliver(ICASH_SYNC_GIVE_UP_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, icash_sync_bench_output_kind(0), ICASH_ENDED);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    outcall_done late;
    CHECK(test, bench_reset() && start(ICASH_OP_COMPLETED));
    late = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_LOST, ICASH_ANSWER_NONE), EVTEST_OK);
    before = *state();
    CHECK_EQ_I64(test, icash_sync_bench_step(ICASH_OUTCALL_DONE, &late, sizeof late, false), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_a_want_queued_at_a_restart_is_matched_to_its_done(ctest_t *test) {
    icash_started started;
    CHECK(test, bench_reset() && bench_quiet() && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    CHECK(test, icash_sync_bench_tick(0));
    started = icash_sync_bench_chosen();
    CHECK_EQ_U64(test, started.operation, ICASH_OP_GROUPS);
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->call, started.call);
    CHECK_EQ_U64(test, state()->operation, ICASH_OP_GROUPS);
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_OK, ICASH_ANSWER_DATA), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_EVENING);
}

static void t_an_unknown_effect_is_never_repeated_on_its_own(ctest_t *test) {
    CHECK(test, bench_reset() && bench_quiet() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, start(ICASH_OP_ADD));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK(test, icash_sync_bench_tick(0));
    icash_sync_bench_at(BENCH_EVENING + ICASH_SYNC_RETRY_BASE_S + 1);
    CHECK_EQ_I64(test, bench_tick_deliver(ICASH_SYNC_RETRY_BASE_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_chosen().operation, ICASH_OP_GROUPS);
}

static void t_a_request_delivered_again_is_handled_as_unknown(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_UPDATE));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_BASE_S);
    CHECK(test, start(ICASH_OP_GROUP_ADD));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->groups_before_push, 1);
    CHECK(test, start(ICASH_OP_GROUP_UPDATE));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->fail_streak, 3);
    CHECK(test, start(ICASH_OP_RECEIPT));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_UNKNOWN, ICASH_ANSWER_NONE), EVTEST_OK);
    CHECK_EQ_U64(test, state()->head_attempts, 0);
}

static void t_an_outcome_this_module_does_not_know_is_handled_as_unknown(ctest_t *test) {
    outcall_done done;
    icash_ended ended;
    CHECK(test, bench_reset() && start(ICASH_OP_ADD));
    done = icash_sync_bench_outcall_done(UNKNOWN_OUTCOME, NULL);
    CHECK_EQ_U64(test, react_done(&done, true), 1);
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_I64(test, icash_sync_bench_step(ICASH_OUTCALL_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->pull_before_push, 1);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static void t_a_reply_this_module_does_not_know_still_ends_the_call(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_DELETED));
    CHECK_EQ_I64(test, answer(OUTCALL_OUTCOME_OK, UNKNOWN_ANSWER), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    outcall_done done;
    CHECK(test, bench_reset() && start(ICASH_OP_OPEN));
    done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, icash_sync_bench_step(ICASH_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    outcall_done done;
    CHECK(test, bench_reset());
    done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    done.call = 5;
    done.operation = ICASH_OP_ITEMS;
    CHECK_EQ_U64(test, react_done(&done, false), 0);
    CHECK(test, start(ICASH_OP_ITEMS));
    done.call = state()->call + 7u;
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    outcall_done done;
    icash_ended ended;
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS));
    done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    ended = icash_sync_bench_ending(ICASH_NOTE_NONE, OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, bench_fold(ICASH_ENDED, &ended, sizeof ended, true), EVTEST_OK);
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    outcall_done done;
    icash_ended ended;
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS));
    done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_U64(test, react_done(&done, false), 1);
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, state()->call);
    CHECK_EQ_U64(test, ended.operation, ICASH_OP_ITEMS);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    clock_tick tick = {.missed = 0};
    outcall_done done;
    CHECK(test, bench_reset() && bench_quiet() && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    before = *state();
    icash_sync_bench_refusing(true);
    CHECK_EQ_I64(test, icash_sync_bench_kit_step(ICASH_CLOCK_TICK, &tick, sizeof tick), EVTEST_REFUSED);
    before.fresh = 0;
    for (uint32_t count = 0; count < ICASH_SYNC_COUNTS; count++) before.left_s[count] = state()->left_s[count];
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_PULL], BENCH_LONG - 1);
    icash_sync_bench_refusing(false);
    CHECK_EQ_I64(test, icash_sync_bench_kit_step(ICASH_CLOCK_TICK, &tick, sizeof tick), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, ICASH_OP_GROUPS);
    done = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    icash_sync_bench_refusing(true);
    CHECK_EQ_I64(test, icash_sync_bench_kit_step(ICASH_OUTCALL_DONE, &done, sizeof done), EVTEST_REFUSED);
    CHECK_EQ_U64(test, state()->operation, ICASH_OP_GROUPS);
    icash_sync_bench_refusing(false);
    CHECK_EQ_I64(test, icash_sync_bench_kit_step(ICASH_OUTCALL_DONE, &done, sizeof done), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
}

CTEST_SUITE("icash_sync_conversation",
            {"starts_empty", t_starts_empty},
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"a_want_queued_at_a_restart_is_matched_to_its_done", t_a_want_queued_at_a_restart_is_matched_to_its_done},
            {"an_unknown_effect_is_never_repeated_on_its_own", t_an_unknown_effect_is_never_repeated_on_its_own},
            {"a_request_delivered_again_is_handled_as_unknown", t_a_request_delivered_again_is_handled_as_unknown},
            {"an_outcome_this_module_does_not_know_is_handled_as_unknown",
             t_an_outcome_this_module_does_not_know_is_handled_as_unknown},
            {"a_reply_this_module_does_not_know_still_ends_the_call", t_a_reply_this_module_does_not_know_still_ends_the_call},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open})
