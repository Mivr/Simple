#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { UNKNOWN_OUTCOME = OUTCALL_OUTCOME_LOST + 1, UNKNOWN_ANSWER = 200 };

static viva_sync_sync before;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static uint32_t react_done(const outcall_done *done, bool stored) {
    if (viva_sync_bench_deliver(VIVA_OUTCALL_DONE, done, sizeof *done, stored) != EVTEST_OK) return UINT32_MAX;
    return viva_sync_bench_outputs();
}

static bool give_up_by_ticks(void) {
    viva_sync_bench_at(bench_now() + VIVA_SYNC_GIVE_UP_S);
    if (!bench_tick(VIVA_SYNC_GIVE_UP_S - 1u)) return false;
    return bench_chosen().operation == VIVA_OP_NONE && state()->operation == VIVA_OP_NONE;
}

static bool call_then_give_up(void) {
    viva_sync_bench_at(bench_now() + 1);
    if (!bench_tick(0)) return false;
    if (bench_chosen().operation != VIVA_OP_NONE) return give_up_by_ticks();
    viva_sync_bench_at(bench_now() + VIVA_SYNC_RETRY_CAP_S + VIVA_SYNC_SPACING_S);
    if (!bench_tick(VIVA_SYNC_RETRY_CAP_S + 1u) || bench_chosen().operation == VIVA_OP_NONE) return false;
    return give_up_by_ticks();
}

static void t_starts_empty(ctest_t *test) {
    static viva_sync_sync empty;
    empty.account_keys = 1;
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_MEM(test, state(), sizeof empty, &empty, sizeof empty);
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), offsetof(viva_sync_sync, wake_s), &empty, offsetof(viva_sync_sync, wake_s));
    CHECK(test, state()->wake_s > 0);
    CHECK(test, viva_sync_bench_quiet() && bench_run_wanted(SYNC_ADAPTER_VIVA));
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), offsetof(viva_sync_sync, wake_s), &empty, offsetof(viva_sync_sync, wake_s));
    CHECK(test, state()->wake_s > 0);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES));
    before = *state();
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_SALES);
    CHECK_EQ_U64(test, state()->call, before.call);
    CHECK_EQ_MEM(test, &state()->arg, sizeof before.arg, &before.arg, sizeof before.arg);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CALL], VIVA_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 1);
    CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_UNKNOWN, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 0);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_LOST, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    CHECK(test, bench_call(VIVA_OP_BENEFICIARIES));
    CHECK_EQ_I64(test, viva_sync_bench_tick_deliver(VIVA_SYNC_GIVE_UP_S - 2u), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, viva_sync_bench_tick_deliver(VIVA_SYNC_GIVE_UP_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_output_kind(0), VIVA_ENDED);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    outcall_done late;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES));
    late = bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_LOST, NULL), EVTEST_OK);
    before = *state();
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &late, sizeof late, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_MEM(test, state(), sizeof before, &before, sizeof before);
}

static void t_a_want_queued_at_a_restart_is_matched_to_its_done(ctest_t *test) {
    viva_started started;
    CHECK(test, viva_sync_bench_reset() && bench_tick(0));
    started = bench_chosen();
    CHECK_EQ_U64(test, started.operation, VIVA_OP_WALLETS);
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, state()->call, started.call);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_WALLETS);
    CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_OK, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_WALLETS], VIVA_SYNC_WALLETS_S);
}

static void t_an_outcome_this_module_does_not_know_is_handled_as_unknown(ctest_t *test) {
    outcall_done done;
    viva_ended ended;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(UNKNOWN_OUTCOME, NULL);
    CHECK_EQ_U64(test, react_done(&done, true), 1);
    CHECK(test, viva_sync_bench_output(VIVA_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
}

static void t_a_reply_this_module_does_not_know_still_ends_the_call(ctest_t *test) {
    viva_done done = viva_sync_bench_done(UNKNOWN_ANSWER, 0, 0);
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_BENEFICIARIES));
    CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_OK, &done), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    outcall_done done;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, react_done(&done, false), 0);
}

static void t_never_more_than_four_viva_calls_in_flight(ctest_t *test) {
    outcall_done done;
    bool given_up = true;
    CHECK(test, viva_sync_bench_reset() && bench_tick(0) && give_up_by_ticks());
    for (uint32_t index = 1; index < VIVA_SYNC_ASKED_CAP; index++) given_up = call_then_give_up() && given_up;
    CHECK(test, given_up);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), VIVA_SYNC_ASKED_CAP);
    CHECK_EQ_U64(test, state()->call, VIVA_SYNC_ASKED_CAP);
    CHECK(test, !call_then_give_up());
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK(test, !call_then_give_up());
    memset(&done, 0, sizeof done);
    done.call = 2;
    done.service = VIVA_SYNC_SERVICE;
    done.operation = state()->asked[1].operation;
    done.outcome = OUTCALL_OUTCOME_LOST;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), VIVA_SYNC_ASKED_CAP - 1u);
    CHECK(test, call_then_give_up());
    CHECK_EQ_U64(test, state()->call, VIVA_SYNC_ASKED_CAP + 1u);
}

static void t_a_done_for_another_service_frees_no_call(ctest_t *test) {
    outcall_done done;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    done = bench_outcall_done(OUTCALL_OUTCOME_OK, NULL);
    done.service = VIVA_SYNC_SERVICE + 1u;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 1);
    done.service = VIVA_SYNC_SERVICE;
    done.operation = VIVA_OP_SALES;
    CHECK_EQ_I64(test, viva_sync_bench_step(VIVA_OUTCALL_DONE, &done, sizeof done, false), EVTEST_OK);
    CHECK_EQ_U64(test, viva_sync_in_flight(state()), 1);
    CHECK_EQ_U64(test, viva_sync_in_flight(NULL), 0);
}

CTEST_SUITE("viva_sync_conversation",
            {"starts_empty", t_starts_empty},
            {"a_wait_open_at_a_restart_is_settled", t_a_wait_open_at_a_restart_is_settled},
            {"a_wait_with_no_answer_ends_at_its_deadline", t_a_wait_with_no_answer_ends_at_its_deadline},
            {"an_answer_after_the_wait_ended_changes_nothing", t_an_answer_after_the_wait_ended_changes_nothing},
            {"a_want_queued_at_a_restart_is_matched_to_its_done", t_a_want_queued_at_a_restart_is_matched_to_its_done},
            {"an_outcome_this_module_does_not_know_is_handled_as_unknown",
             t_an_outcome_this_module_does_not_know_is_handled_as_unknown},
            {"a_reply_this_module_does_not_know_still_ends_the_call",
             t_a_reply_this_module_does_not_know_still_ends_the_call},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"never_more_than_four_viva_calls_in_flight", t_never_more_than_four_viva_calls_in_flight},
            {"a_done_for_another_service_frees_no_call", t_a_done_for_another_service_frees_no_call})
