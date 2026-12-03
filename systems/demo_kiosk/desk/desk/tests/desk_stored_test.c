#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

static bool fold_ask_extreme(uint32_t request) {
    unsigned char payload[DESK_ASK_BYTES + DESK_LABEL_MAX] = {0};
    desk_ask ask = {.request = request, .counter = UINT32_MAX, .amount = INT32_MIN, .label_bytes = DESK_LABEL_MAX};
    memcpy(payload, &ask, sizeof ask);
    memset(payload + sizeof ask, 'z', DESK_LABEL_MAX);
    return desk_bench_fold(DESK_ASK, payload, sizeof payload, true) == EVTEST_OK;
}

static bool fold_answer_extreme(uint32_t request, uint16_t outcome) {
    desk_answer answer = {.total = INT64_MAX, .counter = UINT32_MAX, .request = request, .outcome = outcome};
    return desk_bench_fold(DESK_ANSWER, &answer, sizeof answer, true) == EVTEST_OK;
}

static bool fold_present_extreme(uint16_t system) {
    unsigned char payload[ROLL_PRESENT_BYTES + DESK_LABEL_MAX] = {0};
    roll_present present = {.starts = UINT64_MAX, .system = system, .base = UINT16_MAX, .label_bytes = DESK_LABEL_MAX};
    memcpy(payload, &present, sizeof present);
    return desk_bench_fold(DESK_ROLL_PRESENT, payload, sizeof payload, true) == EVTEST_OK;
}

static bool fold_waiting_extreme(uint32_t request) {
    desk_waiting waiting = {.request = request};
    return desk_bench_fold(DESK_WAITING, &waiting, sizeof waiting, true) == EVTEST_OK;
}

static bool fold_ask_and_waiting_extremes(void) {
    return fold_ask_extreme(255) && fold_ask_extreme(256) && fold_ask_extreme(UINT32_MAX) &&
           fold_waiting_extreme(255) && fold_waiting_extreme(256) && fold_waiting_extreme(UINT32_MAX);
}

static bool fold_answer_and_present_extremes(void) {
    return fold_answer_extreme(255, UINT16_MAX) && fold_answer_extreme(256, 1) && fold_answer_extreme(UINT32_MAX, 2) &&
           fold_present_extreme(16) && fold_present_extreme(0) && fold_present_extreme(17) &&
           fold_present_extreme(UINT16_MAX);
}

static bool fold_all_extremes(void) {
    return fold_ask_and_waiting_extremes() && fold_answer_and_present_extremes();
}

static void t_stored_ask_fold_past_255_changes_nothing(ctest_t *test) {
    static desk_book before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(5, false), EVTEST_OK);
    before = *desk_bench_book();
    CHECK(test, fold_ask_extreme(256) && fold_ask_extreme(UINT32_MAX));
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
}

static void t_stored_waiting_fold_past_255_changes_nothing(ctest_t *test) {
    static desk_book before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(5, false), EVTEST_OK);
    before = *desk_bench_book();
    CHECK(test, fold_waiting_extreme(256) && fold_waiting_extreme(UINT32_MAX));
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
}

static void t_stored_answer_fold_past_255_changes_nothing(ctest_t *test) {
    static desk_book before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(5, false), EVTEST_OK);
    before = *desk_bench_book();
    CHECK(test, fold_answer_extreme(256, 1) && fold_answer_extreme(UINT32_MAX, 2));
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
}

static void t_stored_present_fold_outside_one_to_sixteen_changes_nothing(ctest_t *test) {
    desk_roster before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_present(3, false), EVTEST_OK);
    before = *desk_bench_roster();
    CHECK(test, fold_present_extreme(0) && fold_present_extreme(17) && fold_present_extreme(UINT16_MAX));
    CHECK_EQ_MEM(test, desk_bench_roster(), sizeof before, &before, sizeof before);
}

static void t_stored_present_at_sixteen_with_extreme_fields_counts_once(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK(test, fold_present_extreme(16));
    CHECK_EQ_U64(test, desk_bench_roster()->presents[15], 1);
}

static void t_stored_answer_outcomes_outside_1_to_6_mark_without_waiting(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK(test, fold_answer_extreme(9, 0) && fold_answer_extreme(10, 7) && fold_answer_extreme(11, UINT16_MAX));
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 1);
    CHECK(test, desk_bench_bit(desk_bench_book()->answered, 9));
    CHECK(test, desk_bench_bit(desk_bench_book()->answered, 10));
    CHECK(test, desk_bench_bit(desk_bench_book()->answered, 11));
}

static void t_stored_ask_past_255_is_delivered_without_output(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask_stored(256, 1, 1, "x"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
    CHECK_EQ_I64(test, desk_bench_ask_stored(UINT32_MAX, 0, INT32_MAX, ""), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static void check_other_answer(ctest_t *test, uint16_t reason) {
    unsigned char expected[DESK_ANSWER_BYTES] = {0};
    expected[8] = 9;
    expected[12] = 1;
    expected[16] = DESK_OUTCOME_OTHER;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_refused(1, 9, reason, true), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, expected}));
}

static void t_stored_refusal_with_an_unknown_reason_answers_other(ctest_t *test) {
    check_other_answer(test, 0);
    check_other_answer(test, 3);
    check_other_answer(test, UINT16_MAX);
}

static void t_stored_refusal_with_an_unknown_reason_past_255_answers_nothing(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(256, 1, 0, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
    CHECK_EQ_I64(test, desk_bench_refused(UINT64_MAX, UINT32_MAX, UINT16_MAX, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static void t_stored_added_with_extreme_fields_answers_with_them(ctest_t *test) {
    desk_answer expected = {.total = INT64_MIN, .counter = UINT32_MAX, .request = 255, .outcome = DESK_OUTCOME_ADDED};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(255, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_added(255, INT64_MIN, UINT32_MAX, true), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, &expected}));
}

static void t_stored_refused_with_an_extreme_counter_answers_with_it(ctest_t *test) {
    desk_answer expected = {.counter = UINT32_MAX, .request = 0, .outcome = DESK_OUTCOME_UNKNOWN};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(0, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_refused(0, UINT32_MAX, COUNTS_REFUSED_UNKNOWN, true), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, &expected}));
}

static void t_after_extreme_stored_folds_a_fresh_ask_is_forwarded(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK(test, fold_all_extremes());
    CHECK_EQ_I64(test, desk_bench_ask(1, 1, 1, "x"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 2);
}

static void t_after_extreme_stored_folds_a_seen_request_is_a_duplicate(ctest_t *test) {
    desk_answer expected = {.counter = 4, .request = 255, .outcome = DESK_OUTCOME_DUPLICATE};
    CHECK(test, desk_bench_open());
    CHECK(test, fold_all_extremes());
    CHECK_EQ_I64(test, desk_bench_ask(255, 4, 1, ""), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, &expected}));
}

static void t_after_extreme_stored_folds_state_holds_only_the_in_range_part(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK(test, fold_all_extremes());
    CHECK(test, desk_bench_bit(desk_bench_book()->forwarded, 255));
    CHECK(test, desk_bench_bit(desk_bench_book()->answered, 255));
    CHECK(test, !desk_bench_bit(desk_bench_book()->forwarded, 0));
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 1);
    CHECK_EQ_U64(test, desk_bench_roster()->presents[15], 1);
}

static void t_stored_answer_with_nothing_waiting_leaves_waiting_zero(ctest_t *test) {
    static desk_book expected;
    memset(&expected, 0, sizeof expected);
    CHECK(test, desk_bench_open());
    CHECK(test, fold_answer_extreme(3, DESK_OUTCOME_ADDED) && fold_answer_extreme(4, DESK_OUTCOME_OTHER));
    expected.answered[0] = 0x18u;
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof expected, &expected, sizeof expected);
}

CTEST_SUITE("desk_stored",
            {"stored_ask_fold_past_255_changes_nothing", t_stored_ask_fold_past_255_changes_nothing},
            {"stored_waiting_fold_past_255_changes_nothing", t_stored_waiting_fold_past_255_changes_nothing},
            {"stored_answer_fold_past_255_changes_nothing", t_stored_answer_fold_past_255_changes_nothing},
            {"stored_present_fold_outside_one_to_sixteen_changes_nothing",
             t_stored_present_fold_outside_one_to_sixteen_changes_nothing},
            {"stored_present_at_sixteen_with_extreme_fields_counts_once",
             t_stored_present_at_sixteen_with_extreme_fields_counts_once},
            {"stored_answer_outcomes_outside_1_to_6_mark_without_waiting",
             t_stored_answer_outcomes_outside_1_to_6_mark_without_waiting},
            {"stored_ask_past_255_is_delivered_without_output", t_stored_ask_past_255_is_delivered_without_output},
            {"stored_refusal_with_an_unknown_reason_answers_other",
             t_stored_refusal_with_an_unknown_reason_answers_other},
            {"stored_refusal_with_an_unknown_reason_past_255_answers_nothing",
             t_stored_refusal_with_an_unknown_reason_past_255_answers_nothing},
            {"stored_added_with_extreme_fields_answers_with_them", t_stored_added_with_extreme_fields_answers_with_them},
            {"stored_refused_with_an_extreme_counter_answers_with_it",
             t_stored_refused_with_an_extreme_counter_answers_with_it},
            {"after_extreme_stored_folds_a_fresh_ask_is_forwarded",
             t_after_extreme_stored_folds_a_fresh_ask_is_forwarded},
            {"after_extreme_stored_folds_a_seen_request_is_a_duplicate",
             t_after_extreme_stored_folds_a_seen_request_is_a_duplicate},
            {"after_extreme_stored_folds_state_holds_only_the_in_range_part",
             t_after_extreme_stored_folds_state_holds_only_the_in_range_part},
            {"stored_answer_with_nothing_waiting_leaves_waiting_zero",
             t_stored_answer_with_nothing_waiting_leaves_waiting_zero})
