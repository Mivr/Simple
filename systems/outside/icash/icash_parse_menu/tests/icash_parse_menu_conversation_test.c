#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { FULL_PAGE = 100 };

static uint64_t go_seq;

static bool asked(uint16_t operation) {
    icash_arg arg = menu_bench_arg();
    if (!menu_bench_reset()) return false;
    go_seq = menu_bench_go(operation, &arg);
    return go_seq != 0;
}

static evtest_rc reply(uint64_t seq, const char *json) {
    outcall_answered answered = menu_bench_answered(seq);
    menu_bench_clear();
    return bench_answer_inline(&answered, json);
}

static bool one_result(uint8_t outcome) {
    outcall_result result;
    return bench_records() == 1 && menu_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result) &&
           result.outcome == outcome && result.go_seq == go_seq;
}

static void t_a_first_reply_for_an_open_request_is_answered(ctest_t *test) {
    CHECK(test, asked(ICASH_OP_UPDATE));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':'OK'}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, menu_bench_menu()->gos[0].taken, 1);
}

static void t_a_repeated_reply_is_not_answered_again(ctest_t *test) {
    CHECK(test, asked(ICASH_OP_UPDATE));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':'OK'}"), EVTEST_OK);
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':'OK'}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
}

static void t_a_reply_to_a_request_never_asked_is_not_answered(ctest_t *test) {
    CHECK(test, asked(ICASH_OP_UPDATE));
    CHECK_EQ_U64(test, reply(go_seq + 1u, "{'status':1,'data':'OK'}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
    CHECK_EQ_U64(test, reply(0, "{'status':1,'data':'OK'}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
    CHECK(test, asked(ICASH_OP_RECEIPT));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{}}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
}

static void t_a_reply_after_a_stored_answer_is_not_answered(ctest_t *test) {
    outcall_result stored;
    evtest_event event = {.kind = ICASH_OUTCALL_RESULT, .len = sizeof stored, .payload = &stored, .stored = true};
    CHECK(test, asked(ICASH_OP_ADD));
    memset(&stored, 0, sizeof stored);
    stored.go_seq = go_seq;
    stored.outcome = 200;
    CHECK_EQ_U64(test, evtest_kit_fold(menu_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{'SaleItemID':4}}"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
}

static void t_a_reply_it_does_not_know_still_completes_the_conversation(ctest_t *test) {
    outcall_answered answered;
    CHECK(test, asked(ICASH_OP_UPDATE));
    answered = menu_bench_answered(go_seq);
    answered.outcome = ICASH_PARSE_MENU_DRIVER_AGAIN;
    menu_bench_clear();
    CHECK_EQ_U64(test, bench_answer_inline(&answered, ""), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_UNKNOWN));
    CHECK(test, asked(ICASH_OP_GROUPS));
    answered = menu_bench_answered(go_seq);
    answered.status = 299;
    menu_bench_clear();
    CHECK_EQ_U64(test, menu_bench_answer_blob(&answered, "{'status':1}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_BAD_ANSWER));
    CHECK(test, asked(ICASH_OP_GROUP_ADD));
    CHECK_EQ_U64(test, reply(go_seq, "{'status':1,'data':{'mode':'moved','SaleItemGroupID':3}}"), EVTEST_OK);
    CHECK(test, one_result(OUTCALL_OUTCOME_BAD_ANSWER));
}

static void t_each_driver_outcome_reaches_the_queue_mapped(ctest_t *test) {
    static const uint8_t mapped[] = {
        OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_TOO_LARGE,
        OUTCALL_OUTCOME_BAD_ANSWER,  OUTCALL_OUTCOME_NOT_CONFIGURED, OUTCALL_OUTCOME_LIMITED, OUTCALL_OUTCOME_TOO_LARGE,
        OUTCALL_OUTCOME_UNKNOWN,
    };
    for (uint8_t outcome = 1; outcome <= OUTCALL_DRIVER_OUTCOME_MAX; outcome++) {
        outcall_answered answered;
        CHECK(test, asked(ICASH_OP_ITEMS));
        answered = menu_bench_answered(go_seq);
        answered.outcome = outcome;
        answered.exchanged = 0;
        menu_bench_clear();
        CHECK_EQ_U64(test, bench_answer_inline(&answered, ""), EVTEST_OK);
        CHECK(test, one_result(mapped[outcome - 1u]));
    }
}

CTEST_SUITE("icash_parse_menu_conversation",
            {"a_first_reply_for_an_open_request_is_answered", t_a_first_reply_for_an_open_request_is_answered},
            {"a_repeated_reply_is_not_answered_again", t_a_repeated_reply_is_not_answered_again},
            {"a_reply_to_a_request_never_asked_is_not_answered", t_a_reply_to_a_request_never_asked_is_not_answered},
            {"a_reply_after_a_stored_answer_is_not_answered", t_a_reply_after_a_stored_answer_is_not_answered},
            {"a_reply_it_does_not_know_still_completes_the_conversation",
             t_a_reply_it_does_not_know_still_completes_the_conversation},
            {"each_driver_outcome_reaches_the_queue_mapped", t_each_driver_outcome_reaches_the_queue_mapped})
