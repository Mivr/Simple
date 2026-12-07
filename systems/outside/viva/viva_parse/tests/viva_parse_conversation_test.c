#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

static uint64_t go_seq;

static bool asked(uint16_t operation) {
    viva_arg arg = bench_window_arg();
    arg.page = 1;
    if (!viva_parse_bench_open()) return false;
    go_seq = bench_go(operation, &arg);
    return go_seq != 0;
}

static evtest_rc reply(uint64_t seq, const char *json) {
    outcall_answered answered = bench_answered_of(200);
    answered.go_seq = seq;
    bench_forget();
    return viva_parse_bench_answered(&answered, fx_json(json));
}

static bool one_result(uint8_t outcome) {
    outcall_result result;
    return viva_parse_bench_total() == 1 && viva_parse_bench_result(&result) && result.outcome == outcome && result.go_seq == go_seq;
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, asked(VIVA_OP_WALLETS));
    CHECK_EQ_U64(test, reply(go_seq, "[]"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, bench_walk()->calls[0].answered, 1);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, asked(VIVA_OP_WALLETS));
    CHECK_EQ_U64(test, reply(go_seq, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, reply(go_seq, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, asked(VIVA_OP_WALLETS));
    CHECK_EQ_U64(test, reply(go_seq + 1u, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
    CHECK_EQ_U64(test, reply(0, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
    CHECK(test, asked(VIVA_OP_NONE));
    CHECK_EQ_U64(test, reply(go_seq, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
    CHECK(test, asked(VIVA_OP_TOKEN + 1));
    CHECK_EQ_U64(test, reply(go_seq, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    outcall_result stored;
    CHECK(test, asked(VIVA_OP_SALES));
    memset(&stored, 0, sizeof stored);
    stored.go_seq = go_seq;
    stored.outcome = OUTCALL_OUTCOME_OK;
    CHECK_EQ_U64(test, viva_parse_bench_fold(VIVA_OUTCALL_RESULT, &stored, sizeof stored, true), EVTEST_OK);
    CHECK_EQ_U64(test, reply(go_seq, "{'Success':true,'Transactions':[]}"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_an_answer_to_an_earlier_go_in_the_table_is_read(ctest_t *test) {
    viva_arg arg = viva_parse_bench_arg();
    uint64_t first;
    CHECK(test, asked(VIVA_OP_WALLETS));
    first = go_seq;
    for (uint32_t index = 1; index < VIVA_PARSE_CALLS; index++) CHECK(test, bench_go(VIVA_OP_WALLETS, &arg) != 0);
    CHECK_EQ_U64(test, reply(first, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 1);
    CHECK(test, bench_go(VIVA_OP_WALLETS, &arg) != 0);
    CHECK(test, bench_go(VIVA_OP_WALLETS, &arg) != 0);
    CHECK_EQ_U64(test, reply(first + 1u, "[]"), EVTEST_OK);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, asked(VIVA_OP_WALLETS));
    answered = bench_answered_of(200);
    answered.outcome = VIVA_PARSE_DRIVER_AGAIN;
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_json("")), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_UNKNOWN));
    CHECK(test, asked(VIVA_OP_SALES));
    answered = bench_answered_of(299);
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_json("{'Success':true}")), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_BAD_ANSWER));
    CHECK(test, asked(VIVA_OP_BENEFICIARIES));
    CHECK_EQ_U64(test, reply(go_seq, "{'mode':'moved'}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_BAD_ANSWER));
}

static void t_each_driver_outcome_reaches_the_queue_mapped(ctest_t *test) {
    static const uint8_t mapped[] = {
        OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE,    OUTCALL_OUTCOME_TIMEOUT,
        OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_BAD_ANSWER,     OUTCALL_OUTCOME_NOT_CONFIGURED,
        OUTCALL_OUTCOME_LIMITED,     OUTCALL_OUTCOME_TOO_LARGE,      OUTCALL_OUTCOME_UNKNOWN};
    for (uint8_t outcome = 1; outcome <= OUTCALL_DRIVER_OUTCOME_MAX; outcome++) {
        outcall_answered answered;
        CHECK(test, asked(outcome % 2 == 0 ? VIVA_OP_TOKEN : VIVA_OP_ACCOUNT_TXNS));
        answered = bench_answered_of(200);
        answered.outcome = outcome;
        answered.exchanged = 0;
        bench_forget();
        CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_json("")), EVTEST_OK);
        CHECK(test, one_result(mapped[outcome - 1u]));
    }
}

static void t_a_driver_failure_reads_no_body_and_keeps_its_retry(ctest_t *test) {
    outcall_answered answered;
    outcall_result result;
    viva_done empty;
    CHECK(test, asked(VIVA_OP_SALES));
    answered = bench_answered_of(503);
    answered.outcome = VIVA_PARSE_DRIVER_BUSY;
    answered.retry_after_s = 120;
    bench_forget();
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_json("{'Success':true,'Transactions':[1]}")), EVTEST_OK);
    CHECK(test, viva_parse_bench_result(&result));
    memset(&empty, 0, sizeof empty);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, result.retry_after_s, 120);
    CHECK_EQ_U64(test, result.http_status, 503);
    CHECK_EQ_MEM(test, result.done_arg, sizeof empty, &empty, sizeof empty);
}

CTEST_SUITE("viva_parse_conversation",
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"an_answer_to_an_earlier_go_in_the_table_is_read", t_an_answer_to_an_earlier_go_in_the_table_is_read},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"each_driver_outcome_reaches_the_queue_mapped", t_each_driver_outcome_reaches_the_queue_mapped},
            {"a_driver_failure_reads_no_body_and_keeps_its_retry",
             t_a_driver_failure_reads_no_body_and_keeps_its_retry})
