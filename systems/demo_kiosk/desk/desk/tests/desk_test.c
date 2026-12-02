#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

static desk_answer answer_of(uint32_t request, uint16_t outcome, int64_t total, uint32_t counter) {
    desk_answer answer = {.total = total, .counter = counter, .request = request, .outcome = outcome};
    return answer;
}

static void check_answer(ctest_t *test, desk_answer expected) {
    CHECK(test, desk_bench_only_output(DESK_ANSWER, &expected, sizeof expected));
}

static void t_valid_ask_emits_counts_add_then_waiting(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(7, 3, 25, ""), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 2);
    CHECK(test, desk_bench_output_is(0, DESK_BENCH_FOREIGN_ADD, &(counts_add){.ticket = 7, .counter = 3, .amount = 25},
                                     COUNTS_ADD_BYTES));
    CHECK(test, desk_bench_output_is(1, DESK_WAITING, &(desk_waiting){.request = 7}, DESK_WAITING_BYTES));
}

static void t_label_is_copied_into_counts_add(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(9, 1, 1, "window seat"), EVTEST_OK);
    CHECK(test, evtest_output(desk_bench_get(), 0, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.len, COUNTS_ADD_BYTES + 11);
    CHECK_EQ_MEM(test, payload + COUNTS_ADD_BYTES, 11, "window seat", 11);
}

static void t_a_label_of_thirty_two_bytes_is_copied_whole(ctest_t *test) {
    static const char label[] = "0123456789abcdef0123456789abcdef";
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(9, 1, 1, label), EVTEST_OK);
    CHECK(test, evtest_output(desk_bench_get(), 0, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.len, COUNTS_ADD_BYTES + 32);
    CHECK_EQ_MEM(test, payload + COUNTS_ADD_BYTES, 32, label, 32);
}

static void t_added_answers_outcome_one_with_the_total(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_added(7, 42, 3, false), EVTEST_OK);
    check_answer(test, answer_of(7, DESK_OUTCOME_ADDED, 42, 3));
}

static void t_refused_full_answers_outcome_two(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(8, 5, COUNTS_REFUSED_FULL, false), EVTEST_OK);
    check_answer(test, answer_of(8, DESK_OUTCOME_FULL, 0, 5));
}

static void t_refused_unknown_answers_outcome_three(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(8, 70, COUNTS_REFUSED_UNKNOWN, false), EVTEST_OK);
    check_answer(test, answer_of(8, DESK_OUTCOME_UNKNOWN, 0, 70));
}

static void t_ask_with_a_counter_past_the_limit_answers_outcome_four(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(4, 1001, 5, ""), EVTEST_OK);
    check_answer(test, answer_of(4, DESK_OUTCOME_REJECTED, 0, 1001));
}

static void t_ask_with_an_amount_past_the_limit_answers_outcome_four(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(4, 2, -1001, ""), EVTEST_OK);
    check_answer(test, answer_of(4, DESK_OUTCOME_REJECTED, 0, 2));
}

static void t_ask_for_a_seen_request_answers_outcome_five(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(11, 2, 5, ""), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_ask(11, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_ask(11, 4, 6, "again"), EVTEST_OK);
    check_answer(test, answer_of(11, DESK_OUTCOME_DUPLICATE, 0, 4));
}

static void t_a_seen_request_is_a_duplicate_before_it_is_rejected(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_ask(12, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_ask(12, 0, 5000, ""), EVTEST_OK);
    check_answer(test, answer_of(12, DESK_OUTCOME_DUPLICATE, 0, 0));
}

static void t_unseen_requests_are_not_duplicates(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_ask(11, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_ask(10, 2, 5, ""), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 2);
    CHECK_EQ_I64(test, desk_bench_ask(12, 2, 5, ""), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 2);
}

static void t_a_request_answered_but_never_asked_is_not_a_duplicate(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_answer(13, DESK_OUTCOME_ADDED, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_ask(13, 2, 5, ""), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 2);
}

static void t_a_repeated_reply_is_answered_again_and_lowers_waiting_again(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_fold_waiting(2, false), EVTEST_OK);
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_I64(test, desk_bench_added(1, 5, 1, false), EVTEST_OK);
        check_answer(test, answer_of(1, DESK_OUTCOME_ADDED, 5, 1));
        CHECK_EQ_I64(test, desk_bench_fold_answer(1, DESK_OUTCOME_ADDED, false), EVTEST_OK);
    }
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 0);
}

static void t_a_reply_to_a_request_never_asked_is_answered(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(200, 3, COUNTS_REFUSED_FULL, false), EVTEST_OK);
    check_answer(test, answer_of(200, DESK_OUTCOME_FULL, 0, 3));
}

CTEST_SUITE("desk",
            {"valid_ask_emits_counts_add_then_waiting", t_valid_ask_emits_counts_add_then_waiting},
            {"label_is_copied_into_counts_add", t_label_is_copied_into_counts_add},
            {"a_label_of_thirty_two_bytes_is_copied_whole", t_a_label_of_thirty_two_bytes_is_copied_whole},
            {"added_answers_outcome_one_with_the_total", t_added_answers_outcome_one_with_the_total},
            {"refused_full_answers_outcome_two", t_refused_full_answers_outcome_two},
            {"refused_unknown_answers_outcome_three", t_refused_unknown_answers_outcome_three},
            {"ask_with_a_counter_past_the_limit_answers_outcome_four",
             t_ask_with_a_counter_past_the_limit_answers_outcome_four},
            {"ask_with_an_amount_past_the_limit_answers_outcome_four",
             t_ask_with_an_amount_past_the_limit_answers_outcome_four},
            {"ask_for_a_seen_request_answers_outcome_five", t_ask_for_a_seen_request_answers_outcome_five},
            {"a_seen_request_is_a_duplicate_before_it_is_rejected",
             t_a_seen_request_is_a_duplicate_before_it_is_rejected},
            {"unseen_requests_are_not_duplicates", t_unseen_requests_are_not_duplicates},
            {"a_request_answered_but_never_asked_is_not_a_duplicate",
             t_a_request_answered_but_never_asked_is_not_a_duplicate},
            {"a_repeated_reply_is_answered_again_and_lowers_waiting_again",
             t_a_repeated_reply_is_answered_again_and_lowers_waiting_again},
            {"a_reply_to_a_request_never_asked_is_answered", t_a_reply_to_a_request_never_asked_is_answered})
