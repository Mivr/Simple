#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;
static outcall_calls before;

static uint64_t open_and_send(ctest_t *test, uint32_t call) {
    uint64_t go_seq;
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
    go_seq = outcall_bench_send(call, 1, outcall_bench_t0);
    CHECK(test, go_seq != 0u);
    return go_seq;
}

static outcall_done done_of(uint32_t call, uint8_t outcome, uint16_t status) {
    outcall_want want = outcall_bench_want_of(call, 1, 0, 1);
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.service = 1;
    done.operation = want.operation;
    done.outcome = outcome;
    done.http_status = status;
    done.attempts = 1;
    return done;
}

static bool nothing_out(void) {
    return evtest_output_count(&outcall_bench_kit()->bench) == 0u;
}

static void keep_state(void) {
    memcpy(&before, outcall_bench_calls(), sizeof before);
}

static bool state_kept(void) {
    return memcmp(&before, outcall_bench_calls(), sizeof before) == 0;
}

static void check_unknown_outcome(ctest_t *test, uint8_t outcome, uint8_t exchanged) {
    uint64_t go_seq = open_and_send(test, 4);
    outcall_result result = outcall_bench_result_of(go_seq, outcome, exchanged, 200);
    outcall_done expected = done_of(4, OUTCALL_OUTCOME_UNKNOWN, 200);
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_RESULT, &result, sizeof result, outcall_bench_t0),
                 EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_gos(4), 1);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_an_outcome_it_does_not_know_is_unknown(ctest_t *test) {
    check_unknown_outcome(test, 11, 1);
    check_unknown_outcome(test, 11, 0);
    check_unknown_outcome(test, UINT8_MAX, 0);
}

static void t_a_driver_outcome_it_does_not_know_ends_unknown(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 4);
    outcall_answered answered = outcall_bench_answered_of(go_seq, 10, 200);
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_ANSWERED, &answered, sizeof answered, outcall_bench_t0),
                 EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    CHECK_EQ_U64(test, outcall_bench_done_at(0).outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 5);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_OK, 1, 200);
    outcall_done expected = done_of(5, OUTCALL_OUTCOME_OK, 200);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
    keep_state();
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + 2 * second), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + 3 * second), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_U64(test, outcall_bench_dones(5), 1);
    CHECK_EQ_U64(test, outcall_bench_calls()->strays, 2);
    before.strays = 2;
    CHECK(test, state_kept());
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void check_stray(ctest_t *test, uint64_t go_seq) {
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_OK, 1, 200);
    uint32_t strays = outcall_bench_calls()->strays;
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_U64(test, outcall_bench_calls()->strays, strays + 1u);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].phase, OUTCALL_PHASE_FLYING);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 6);
    check_stray(test, 0);
    check_stray(test, go_seq + 1u);
    check_stray(test, go_seq - 1u);
    check_stray(test, UINT64_MAX);
    CHECK_EQ_U64(test, outcall_bench_dones(6), 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 7);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_OK, 1, 200);
    outcall_done stored = done_of(7, OUTCALL_OUTCOME_OK, 200);
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_RESULT, &result, sizeof result, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_DONE, &stored, sizeof stored, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    keep_state();
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK(test, nothing_out());
    CHECK_EQ_U64(test, outcall_bench_dones(7), 0);
    before.strays++;
    CHECK(test, state_kept());
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_first_reply_for_a_seen_unanswered_request_is_answered(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 8);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_REFUSED, 1, 409);
    outcall_done expected = done_of(8, OUTCALL_OUTCOME_REFUSED, 409);
    result.commands = 3;
    result.retry_after_s = 0;
    memset(result.done_arg, 0xA5, sizeof result.done_arg);
    expected.commands = 3;
    memset(expected.done_arg, 0xA5, sizeof expected.done_arg);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_U64(test, outcall_bench_faults(), 0);
}

static void t_a_stored_done_alone_closes_nothing(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 9);
    outcall_done stored = done_of(9, OUTCALL_OUTCOME_OK, 200);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_OK, 1, 200);
    stored.attempts = 0;
    keep_state();
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_DONE, &stored, sizeof stored, outcall_bench_t0), EVTEST_OK);
    CHECK(test, state_kept());
    stored.attempts = 2;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_DONE, &stored, sizeof stored, outcall_bench_t0), EVTEST_OK);
    CHECK(test, state_kept());
    stored.attempts = 1;
    CHECK_EQ_I64(test, outcall_bench_fold(OUTCALL_BENCH_DONE, &stored, sizeof stored, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->strays, 1);
}

static void t_a_bad_answer_reaches_the_asker_with_status_and_length_only(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 10);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_BAD_ANSWER, 1, 502);
    outcall_done expected = done_of(10, OUTCALL_OUTCOME_BAD_ANSWER, 502);
    uint32_t length = 4321;
    memcpy(result.done_arg, &length, sizeof length);
    memcpy(expected.done_arg, &length, sizeof length);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
    CHECK_EQ_U64(test, outcall_bench_calls()->count, 0);
}

static void t_a_bad_answer_from_the_driver_is_bad_answer_with_its_status(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 11);
    outcall_answered answered = outcall_bench_answered_of(go_seq, 5, 200);
    outcall_done expected = done_of(11, OUTCALL_OUTCOME_BAD_ANSWER, 200);
    outcall_done actual;
    CHECK_EQ_I64(test, outcall_bench_answered(&answered, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_RESULT), 1);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 1);
    actual = outcall_bench_done_at(0);
    CHECK_EQ_MEM(test, &actual, sizeof actual, &expected, sizeof expected);
}

static void t_each_known_outcome_is_passed_to_the_asker_unchanged(ctest_t *test) {
    for (uint8_t outcome = 0; outcome <= OUTCALL_OUTCOME_MAX; outcome++) {
        uint64_t go_seq = open_and_send(test, 12);
        outcall_result result = outcall_bench_result_of(go_seq, outcome, 1, 200);
        outcall_done expected = done_of(12, outcome, 200);
        CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
        CHECK(test, outcall_bench_only_done(&expected));
    }
}

static void t_a_status_past_599_reaches_the_asker_as_zero(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 13);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_REFUSED, 1, 600);
    outcall_done expected = done_of(13, OUTCALL_OUTCOME_REFUSED, 0);
    CHECK_EQ_I64(test, outcall_bench_step_stored(OUTCALL_BENCH_RESULT, &result, sizeof result, outcall_bench_t0),
                 EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
}

static void t_a_status_at_599_reaches_the_asker(ctest_t *test) {
    uint64_t go_seq = open_and_send(test, 14);
    outcall_result result = outcall_bench_result_of(go_seq, OUTCALL_OUTCOME_REFUSED, 1, 599);
    outcall_done expected = done_of(14, OUTCALL_OUTCOME_REFUSED, 599);
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0), EVTEST_OK);
    CHECK(test, outcall_bench_only_done(&expected));
}

CTEST_SUITE("outcall_reply", {"an_outcome_it_does_not_know_is_unknown", t_an_outcome_it_does_not_know_is_unknown},
            {"a_driver_outcome_it_does_not_know_ends_unknown", t_a_driver_outcome_it_does_not_know_ends_unknown},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_first_reply_for_a_seen_unanswered_request_is_answered",
             t_a_first_reply_for_a_seen_unanswered_request_is_answered},
            {"a_stored_done_alone_closes_nothing", t_a_stored_done_alone_closes_nothing},
            {"a_bad_answer_reaches_the_asker_with_status_and_length_only",
             t_a_bad_answer_reaches_the_asker_with_status_and_length_only},
            {"a_bad_answer_from_the_driver_is_bad_answer_with_its_status",
             t_a_bad_answer_from_the_driver_is_bad_answer_with_its_status},
            {"each_known_outcome_is_passed_to_the_asker_unchanged",
             t_each_known_outcome_is_passed_to_the_asker_unchanged},
            {"a_status_past_599_reaches_the_asker_as_zero", t_a_status_past_599_reaches_the_asker_as_zero},
            {"a_status_at_599_reaches_the_asker", t_a_status_at_599_reaches_the_asker})
