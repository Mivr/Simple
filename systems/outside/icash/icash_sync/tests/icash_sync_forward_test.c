#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { NEW_GROUP = 40, OTHER_SYSTEM = BENCH_SYSTEM + 1 };

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static bool start(uint16_t operation) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = BENCH_CHANGE;
    arg.rev = BENCH_REV;
    arg.group = operation == ICASH_OP_GROUP_UPDATE ? (uint32_t)BENCH_GROUP : 0u;
    return bench_in_flight(operation, &arg);
}

static uint64_t seq_of(uint16_t kind) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < icash_sync_bench_outputs(); index++) {
        if (evtest_output(&icash_sync_bench_kit()->bench, index, &head, &payload) && head.kind == kind) return head.seq;
    }
    return 0;
}

static uint64_t forward(uint16_t operation, uint8_t outcome, uint8_t answer, uint16_t kind) {
    icash_done done = bench_done(answer, 0, 0);
    done.pos_id = NEW_GROUP;
    if (!start(operation) || icash_sync_bench_answer(outcome, &done) != EVTEST_OK) return 0;
    return seq_of(kind);
}

static evtest_rc route_back(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = OUTSIDE_FOREIGN_POS_CHANGE_DONE, .emit_kind = 9,
                               .origin_system = origin_system};
    return icash_sync_bench_step(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, false);
}

static bool unsure_is(uint32_t change, uint16_t operation) {
    icash_unsure unsure = {.change = change, .operation = operation};
    return evtest_only_output(&icash_sync_bench_kit()->bench, &(evtest_expect){ICASH_UNSURE, sizeof unsure, &unsure});
}

static void t_the_book_remembers_the_seq_of_its_own_pos_change_done(ctest_t *test) {
    pos_change_done applied;
    const uint16_t order[] = {OUTSIDE_FOREIGN_POS_CHANGE_DONE, ICASH_ENDED};
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    CHECK(test, seq != 0);
    CHECK(test, bench_kinds(order, 2));
    CHECK(test, bench_output(OUTSIDE_FOREIGN_POS_CHANGE_DONE, &applied, sizeof applied));
    CHECK_EQ_U64(test, applied.change, BENCH_CHANGE);
    CHECK_EQ_U64(test, applied.rev, BENCH_REV);
    CHECK_EQ_U64(test, applied.pos_id, NEW_GROUP);
    CHECK_EQ_U64(test, state()->book[0].seq, seq);
    CHECK_EQ_U64(test, state()->book[0].change, BENCH_CHANGE);
    CHECK_EQ_U64(test, state()->book[0].operation, ICASH_OP_ADD);
    CHECK_EQ_U64(test, state()->book[0].open, 1);
    CHECK_EQ_U64(test, state()->book_next, 1);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE, ICASH_OP_ADD));
    CHECK_EQ_U64(test, state()->pull_before_push, 1);
    CHECK_EQ_U64(test, state()->pull_wanted, 1);
    CHECK_EQ_U64(test, state()->book[0].open, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static void t_a_refusal_routed_back_of_an_update_result_is_retried(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_UPDATE, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED,
                  OUTSIDE_FOREIGN_POS_CHANGE_REFUSED);
    CHECK(test, seq != 0);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], 0);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE, ICASH_OP_UPDATE));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_BASE_S);
    CHECK_EQ_U64(test, state()->fail_streak, 1);
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
}

static void t_a_refusal_of_a_category_result_waits_for_a_list(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_GROUP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CATEGORY_DONE);
    CHECK(test, seq != 0);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE, ICASH_OP_GROUP_ADD));
    CHECK_EQ_U64(test, state()->groups_before_push, 1);
    seq = forward(ICASH_OP_GROUP_UPDATE, OUTCALL_OUTCOME_REFUSED, ICASH_ANSWER_CHANGE_REFUSED,
                  OUTSIDE_FOREIGN_POS_CATEGORY_REFUSED);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE, ICASH_OP_GROUP_UPDATE));
}

static void t_a_second_refusal_for_the_same_forward_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
}

static void t_a_refusal_for_a_request_never_forwarded_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    CHECK_EQ_I64(test, route_back(7, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    seq = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    CHECK_EQ_I64(test, route_back(seq + 1u, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, route_back(0, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
}

static void t_a_refusal_from_another_system_number_answers_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    CHECK_EQ_I64(test, route_back(seq, OTHER_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, state()->book[0].open, 1);
    CHECK_EQ_U64(test, state()->pull_before_push, 0);
}

static void t_a_refusal_routed_back_forwards_nothing(ctest_t *test) {
    uint64_t seq;
    CHECK(test, bench_reset());
    seq = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    CHECK_EQ_I64(test, route_back(seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 1);
    CHECK_EQ_U64(test, seq_of(OUTSIDE_FOREIGN_POS_CHANGE_DONE), 0);
    CHECK_EQ_U64(test, seq_of(ICASH_UNSURE) != 0, 1);
}

static void t_the_book_keeps_the_last_eight_forwards(ctest_t *test) {
    uint64_t first, last = 0;
    bool all = true;
    CHECK(test, bench_reset());
    first = forward(ICASH_OP_ADD, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
    for (uint32_t index = 0; index < ICASH_SYNC_BOOK_CAP; index++) {
        last = forward(ICASH_OP_UPDATE, OUTCALL_OUTCOME_OK, ICASH_ANSWER_CHANGE_DONE, OUTSIDE_FOREIGN_POS_CHANGE_DONE);
        all = last != 0 && all;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, state()->book_next, 1);
    CHECK_EQ_I64(test, route_back(first, BENCH_SYSTEM), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_I64(test, route_back(last, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, unsure_is(BENCH_CHANGE, ICASH_OP_UPDATE));
}

static bool refused_reason(char *reason) {
    pos_failure failure;
    icash_done done = bench_done(ICASH_ANSWER_CHANGE_REFUSED, 0, 0);
    if (icash_sync_bench_answer(OUTCALL_OUTCOME_REFUSED, &done) != EVTEST_OK) return false;
    if (!bench_output(OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, &failure, sizeof failure)) return false;
    memcpy(reason, failure.reason, sizeof failure.reason);
    return failure.change == BENCH_CHANGE && failure.rev == BENCH_REV;
}

static void t_a_refusal_text_reaches_the_refused_change(ctest_t *test) {
    char reason[POS_REASON_BYTES];
    char expected[POS_REASON_BYTES] = "Invented: price below the floor";
    CHECK(test, bench_reset() && start(ICASH_OP_ADD));
    CHECK(test, bench_refusal_text(state()->call, expected));
    CHECK_EQ_U64(test, state()->reason_set, 1);
    CHECK(test, refused_reason(reason));
    CHECK_EQ_MEM(test, reason, sizeof reason, expected, sizeof expected);
    CHECK_EQ_U64(test, state()->reason_set, 0);
}

static void t_a_refused_change_without_a_text_has_an_empty_reason(ctest_t *test) {
    static const char empty[POS_REASON_BYTES];
    char reason[POS_REASON_BYTES];
    CHECK(test, bench_reset() && start(ICASH_OP_UPDATE));
    CHECK(test, refused_reason(reason));
    CHECK_EQ_MEM(test, reason, sizeof reason, empty, sizeof empty);
    CHECK(test, start(ICASH_OP_ADD) && bench_refusal_text(state()->call + 1u, "Invented: not ours"));
    CHECK_EQ_U64(test, state()->reason_set, 0);
    CHECK(test, refused_reason(reason));
    CHECK_EQ_MEM(test, reason, sizeof reason, empty, sizeof empty);
}

static void t_a_result_for_another_change_or_class_is_not_booked(ctest_t *test) {
    pos_change_done other = {.change = BENCH_CHANGE + 1u, .rev = BENCH_REV, .pos_id = NEW_GROUP};
    pos_category_done group = {.change = BENCH_CHANGE, .rev = BENCH_REV, .group = NEW_GROUP};
    pos_change_done own = {.change = BENCH_CHANGE, .rev = BENCH_REV, .pos_id = NEW_GROUP};
    CHECK(test, bench_reset() && start(ICASH_OP_ADD));
    CHECK_EQ_I64(test, bench_fold(OUTSIDE_FOREIGN_POS_CHANGE_DONE, &other, sizeof other, false), EVTEST_OK);
    CHECK_EQ_I64(test, bench_fold(OUTSIDE_FOREIGN_POS_CATEGORY_DONE, &group, sizeof group, false), EVTEST_OK);
    CHECK_EQ_U64(test, state()->book_next, 0);
    CHECK_EQ_U64(test, state()->book[0].open, 0);
    CHECK_EQ_I64(test, bench_fold(OUTSIDE_FOREIGN_POS_CHANGE_DONE, &own, sizeof own, false), EVTEST_OK);
    CHECK_EQ_U64(test, state()->book[0].open, 1);
    CHECK_EQ_U64(test, state()->book[0].change, BENCH_CHANGE);
}

CTEST_SUITE("icash_sync_forward",
            {"the_book_remembers_the_seq_of_its_own_pos_change_done",
             t_the_book_remembers_the_seq_of_its_own_pos_change_done},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"a_refusal_routed_back_of_an_update_result_is_retried",
             t_a_refusal_routed_back_of_an_update_result_is_retried},
            {"a_refusal_of_a_category_result_waits_for_a_list", t_a_refusal_of_a_category_result_waits_for_a_list},
            {"a_second_refusal_for_the_same_forward_answers_nothing",
             t_a_second_refusal_for_the_same_forward_answers_nothing},
            {"a_refusal_for_a_request_never_forwarded_answers_nothing",
             t_a_refusal_for_a_request_never_forwarded_answers_nothing},
            {"a_refusal_from_another_system_number_answers_nothing",
             t_a_refusal_from_another_system_number_answers_nothing},
            {"a_refusal_routed_back_forwards_nothing", t_a_refusal_routed_back_forwards_nothing},
            {"the_book_keeps_the_last_eight_forwards", t_the_book_keeps_the_last_eight_forwards},
            {"a_refusal_text_reaches_the_refused_change", t_a_refusal_text_reaches_the_refused_change},
            {"a_refused_change_without_a_text_has_an_empty_reason",
             t_a_refused_change_without_a_text_has_an_empty_reason},
            {"a_result_for_another_change_or_class_is_not_booked", t_a_result_for_another_change_or_class_is_not_booked})
