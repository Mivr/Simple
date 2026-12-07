#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

static uint64_t go_seq;

static bool asked(uint16_t operation) {
    icash_arg arg = receipts_bench_arg();
    if (!receipts_bench_reset()) return false;
    go_seq = receipts_bench_go(operation, &arg);
    return go_seq != 0;
}

static evtest_rc reply(uint64_t seq, const char *json) {
    outcall_answered answered = receipts_bench_answered(seq);
    receipts_bench_clear();
    return receipts_bench_answer_inline(&answered, json);
}

static bool one_result(uint8_t outcome) {
    outcall_result result;
    return receipts_bench_records() == 1 && receipts_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result) &&
           result.outcome == outcome && result.go_seq == go_seq;
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, asked(ICASH_OP_RECEIPT));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, bench_receipts()->gos[0].taken, 1);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, asked(ICASH_OP_RECEIPT));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    static const uint16_t others[] = {ICASH_OP_LOGIN, ICASH_OP_ITEMS, ICASH_OP_ADD, ICASH_OP_UPDATE, ICASH_OP_GROUPS,
                                      ICASH_OP_GROUP_ADD, ICASH_OP_GROUP_UPDATE, 11, 0xFFFF};
    CHECK(test, asked(ICASH_OP_RECEIPT));
    CHECK_EQ_U64(test, reply(go_seq + 1u, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    CHECK_EQ_U64(test, reply(0, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, asked(others[index]));
        CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{}}"), EVTEST_OK);
        CHECK_EQ_U64(test, receipts_bench_records(), 0);
        CHECK_EQ_U64(test, bench_receipts()->gos[0].used, 0);
    }
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    outcall_result stored;
    evtest_event event = {.kind = ICASH_OUTCALL_RESULT, .len = sizeof stored, .payload = &stored, .stored = true};
    CHECK(test, asked(ICASH_OP_RECEIPT));
    memset(&stored, 0, sizeof stored);
    stored.go_seq = go_seq;
    stored.outcome = 200;
    CHECK_EQ_U64(test, evtest_kit_fold(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, asked(ICASH_OP_RECEIPT));
    answered = receipts_bench_answered(go_seq);
    answered.outcome = ICASH_PARSE_RECEIPTS_DRIVER_AGAIN;
    receipts_bench_clear();
    CHECK_EQ_U64(test, receipts_bench_answer_inline(&answered, ""), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_UNKNOWN));
    CHECK(test, asked(ICASH_OP_OPEN));
    answered = receipts_bench_answered(go_seq);
    answered.status = 299;
    receipts_bench_clear();
    CHECK_EQ_U64(test, receipts_bench_answer_blob(&answered, "{'status':1}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_BAD_ANSWER));
    CHECK(test, asked(ICASH_OP_DELETED));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':7,'data':{'Data':[]}}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_BAD_ANSWER));
}

static void t_each_driver_outcome_reaches_the_queue_mapped(ctest_t *test) {
    static const uint8_t mapped[] = {
        OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE,    OUTCALL_OUTCOME_TIMEOUT,
        OUTCALL_OUTCOME_TOO_LARGE,   OUTCALL_OUTCOME_BAD_ANSWER,     OUTCALL_OUTCOME_NOT_CONFIGURED,
        OUTCALL_OUTCOME_LIMITED,     OUTCALL_OUTCOME_TOO_LARGE,      OUTCALL_OUTCOME_UNKNOWN,
    };
    for (uint8_t outcome = 1; outcome <= OUTCALL_DRIVER_OUTCOME_MAX; outcome++) {
        outcall_answered answered;
        CHECK(test, asked(ICASH_OP_COMPLETED));
        answered = receipts_bench_answered(go_seq);
        answered.outcome = outcome;
        answered.exchanged = 0;
        receipts_bench_clear();
        CHECK_EQ_U64(test, receipts_bench_answer_inline(&answered, ""), EVTEST_OK);
        CHECK(test, one_result(mapped[outcome - 1u]));
    }
}

static void t_an_outcome_this_module_does_not_know_is_handled_as_unknown(ctest_t *test) {
    outcall_answered answered;
    evtest_event event = {.kind = ICASH_OUTCALL_ANSWERED, .len = sizeof answered, .payload = &answered,
                          .time_us = (int64_t)BENCH_NOW * 1000000, .stored = true};
    CHECK(test, asked(ICASH_OP_OPEN));
    answered = receipts_bench_answered(go_seq);
    answered.outcome = OUTCALL_DRIVER_OUTCOME_MAX + 1u;
    receipts_bench_clear();
    CHECK_EQ_U64(test, evtest_kit_step(receipts_bench_kit(), &event), EVTEST_OK);
    bench_keep_outputs();
    CHECK(test, one_result(OUTCALL_OUTCOME_UNKNOWN));
}

CTEST_SUITE("icash_parse_receipts_conversation",
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"each_driver_outcome_reaches_the_queue_mapped", t_each_driver_outcome_reaches_the_queue_mapped},
            {"an_outcome_this_module_does_not_know_is_handled_as_unknown",
             t_an_outcome_this_module_does_not_know_is_handled_as_unknown})
