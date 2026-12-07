#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { OTHER_SYSTEM = BENCH_SYSTEM + 1, ROUNDS = 2 };

static const char invented_reason[] = "Invented: the table is already taken";

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static bool start(uint16_t operation) {
    d1_arg_change arg = bench_change_arg(BENCH_CHANGE, ROUNDS);
    return bench_open_call(operation, &arg);
}

static d1_done_change verdict_of(uint8_t verdict) {
    d1_done_change done = bench_change_done(verdict, BENCH_CHANGE);
    if (verdict == D1_DONE_FAILED) memcpy(done.reserved_tail, invented_reason, sizeof invented_reason - 1u);
    return done;
}

static uint64_t forward(uint16_t operation, uint8_t verdict, uint16_t kind) {
    d1_done_change done = verdict_of(verdict);
    if (!start(operation) || d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done) != EVTEST_OK) return 0;
    return bench_output_seq(kind);
}

static uint64_t applied(void) {
    return forward(D1_OP_PUSH, D1_DONE_APPLIED, OUTSIDE_FOREIGN_RESERVATIONS_APPLY);
}

static evtest_rc route_back(uint64_t origin_seq, uint16_t origin_system, uint16_t kind) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = kind, .emit_kind = 9, .origin_system = origin_system};
    return d1_sync_bench_step(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, false);
}

static bool unsure_is(uint32_t change) {
    d1_unsure unsure = {.change = change};
    return evtest_only_output(&d1_sync_bench_kit()->bench, &(evtest_expect){D1_UNSURE, sizeof unsure, &unsure});
}

static void t_the_book_remembers_the_seq_of_its_own_reservations_apply(ctest_t *test) {
    reservations_outcome outcome;
    const uint16_t order[] = {OUTSIDE_FOREIGN_RESERVATIONS_APPLY, D1_ENDED};
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    seq = applied();
    CHECK(test, seq != 0);
    CHECK(test, d1_sync_bench_kinds(order, 2));
    CHECK(test, d1_sync_bench_output(OUTSIDE_FOREIGN_RESERVATIONS_APPLY, &outcome, sizeof outcome));
    CHECK_EQ_U64(test, outcome.change, BENCH_CHANGE);
    CHECK_EQ_U64(test, state()->book[0].seq, seq);
    CHECK_EQ_U64(test, state()->book[0].change, BENCH_CHANGE);
    CHECK_EQ_U64(test, state()->book[0].operation, D1_OP_PUSH);
    CHECK_EQ_U64(test, state()->book[0].rounds, ROUNDS);
    CHECK_EQ_U64(test, state()->book[0].open, 1);
    CHECK_EQ_U64(test, state()->book_next, 1);
    CHECK_EQ_U64(test, state()->push_change, 0);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    seq = applied();
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE));
    CHECK_EQ_U64(test, state()->book[0].open, 0);
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
    CHECK_EQ_U64(test, state()->push_rounds, ROUNDS + 1);
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], 0);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], 0);
}

static void t_a_refusal_routed_back_of_a_failed_change_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    seq = forward(D1_OP_CHECK, D1_DONE_FAILED, OUTSIDE_FOREIGN_RESERVATIONS_FAIL);
    CHECK(test, seq != 0);
    CHECK_EQ_U64(test, state()->book[0].operation, D1_OP_CHECK);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_FAIL), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE));
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    seq = applied();
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_I64(test, route_back(7, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    seq = applied();
    CHECK_EQ_I64(test, route_back(seq + 1u, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, route_back(0, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    seq = applied();
    CHECK_EQ_I64(test, route_back(seq, OTHER_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, state()->book[0].open, 1);
    CHECK_EQ_U64(test, state()->push_change, 0);
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, d1_sync_bench_reset());
    seq = applied();
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_output_seq(OUTSIDE_FOREIGN_RESERVATIONS_APPLY), 0);
    CHECK_EQ_U64(test, bench_output_seq(D1_UNSURE) != 0, 1);
}

static void t_the_book_keeps_the_last_eight_forwards(ctest_t *test) {
    uint64_t first, last = 0;
    bool all = true;
    CHECK(test, d1_sync_bench_reset());
    first = applied();
    for (uint32_t index = 0; index < D1_SYNC_BOOK_CAP; index++) {
        last = forward(D1_OP_CHECK, D1_DONE_APPLIED, OUTSIDE_FOREIGN_RESERVATIONS_APPLY);
        all = last != 0 && all;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, state()->book_next, 1);
    CHECK_EQ_I64(test, route_back(first, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, route_back(last, BENCH_SYSTEM, OUTSIDE_FOREIGN_RESERVATIONS_APPLY), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE));
}

static void t_a_failed_reason_reaches_reservations_fail(ctest_t *test) {
    reservations_outcome outcome;
    char expected[RESERVATIONS_OUTCOME_REASON_BYTES] = {0};
    d1_done_change done = bench_change_done(D1_DONE_FAILED, BENCH_CHANGE);
    memcpy(expected, invented_reason, sizeof invented_reason - 1u);
    CHECK(test, d1_sync_bench_reset() && forward(D1_OP_PUSH, D1_DONE_FAILED, OUTSIDE_FOREIGN_RESERVATIONS_FAIL) != 0);
    CHECK(test, d1_sync_bench_output(OUTSIDE_FOREIGN_RESERVATIONS_FAIL, &outcome, sizeof outcome));
    CHECK_EQ_U64(test, outcome.change, BENCH_CHANGE);
    CHECK(test, memcmp(outcome.reason, expected, sizeof expected) == 0);
    memset(done.reserved_tail, 'x', sizeof done.reserved_tail);
    memset(expected, 0, sizeof expected);
    memset(expected, 'x', sizeof done.reserved_tail);
    CHECK(test, start(D1_OP_CHECK) && d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done) == EVTEST_OK);
    CHECK(test, d1_sync_bench_output(OUTSIDE_FOREIGN_RESERVATIONS_FAIL, &outcome, sizeof outcome));
    CHECK(test, memcmp(outcome.reason, expected, sizeof expected) == 0);
}

static void t_only_a_settled_answer_is_forwarded(ctest_t *test) {
    static const uint8_t verdicts[] = {D1_DONE_NONE, D1_DONE_ROWS, D1_DONE_NOT_APPLIED, D1_DONE_UNSURE, 200};
    d1_done_change done = verdict_of(D1_DONE_APPLIED);
    for (uint32_t index = 0; index < sizeof verdicts; index++) {
        CHECK(test, d1_sync_bench_reset() && forward(D1_OP_PUSH, verdicts[index], D1_ENDED) != 0);
        CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    }
    CHECK(test, d1_sync_bench_reset() && start(D1_OP_PUSH));
    CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_UNKNOWN, &done), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, d1_sync_bench_output_kind(0), D1_ENDED);
    CHECK_EQ_U64(test, state()->book_next, 0);
}

static void t_a_result_for_another_change_or_call_is_not_booked(ctest_t *test) {
    reservations_outcome other = {.change = BENCH_CHANGE + 1u};
    reservations_outcome own = {.change = BENCH_CHANGE};
    d1_arg_page page = bench_page_arg(0, D1_PAGE_GAPS_OK);
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_I64(test, d1_sync_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_APPLY, &own, sizeof own, false), EVTEST_OK);
    CHECK(test, bench_open_call(D1_OP_EVENTS, &page));
    CHECK_EQ_I64(test, d1_sync_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_APPLY, &own, sizeof own, false), EVTEST_OK);
    CHECK(test, bench_end(OUTCALL_OUTCOME_TIMEOUT, 0, 0, NULL) && start(D1_OP_PUSH));
    CHECK_EQ_I64(test, d1_sync_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_FAIL, &other, sizeof other, false), EVTEST_OK);
    CHECK_EQ_U64(test, state()->book_next, 0);
    CHECK_EQ_U64(test, state()->book[0].open, 0);
    CHECK_EQ_I64(test, d1_sync_bench_fold(OUTSIDE_FOREIGN_RESERVATIONS_FAIL, &own, sizeof own, false), EVTEST_OK);
    CHECK_EQ_U64(test, state()->book[0].open, 1);
    CHECK_EQ_U64(test, state()->book[0].change, BENCH_CHANGE);
}

CTEST_SUITE("d1_sync_forward",
            {"the_book_remembers_the_seq_of_its_own_reservations_apply",
             t_the_book_remembers_the_seq_of_its_own_reservations_apply},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_routed_back_of_a_failed_change_is_answered",
             t_a_refusal_routed_back_of_a_failed_change_is_answered},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"the_book_keeps_the_last_eight_forwards", t_the_book_keeps_the_last_eight_forwards},
            {"a_failed_reason_reaches_reservations_fail", t_a_failed_reason_reaches_reservations_fail},
            {"only_a_settled_answer_is_forwarded", t_only_a_settled_answer_is_forwarded},
            {"a_result_for_another_change_or_call_is_not_booked",
             t_a_result_for_another_change_or_call_is_not_booked})
