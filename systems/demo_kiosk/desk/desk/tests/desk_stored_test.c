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
    desk_book before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_ask(5, false), EVTEST_OK);
    before = *desk_bench_book();
    CHECK(test, fold_ask_extreme(256) && fold_ask_extreme(UINT32_MAX));
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
}

static void t_stored_waiting_fold_past_255_changes_nothing(ctest_t *test) {
    desk_book before;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(5, false), EVTEST_OK);
    before = *desk_bench_book();
    CHECK(test, fold_waiting_extreme(256) && fold_waiting_extreme(UINT32_MAX));
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof before, &before, sizeof before);
}

static void t_stored_answer_fold_past_255_changes_nothing(ctest_t *test) {
    desk_book before;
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

static void t_stored_answer_outcomes_outside_1_to_5_mark_without_waiting(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(1, false), EVTEST_OK);
    CHECK(test, fold_answer_extreme(9, 0) && fold_answer_extreme(10, 6) && fold_answer_extreme(11, UINT16_MAX));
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

static void t_stored_refused_with_a_reason_outside_one_and_two_answers_nothing(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(1, 1, 0, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
    CHECK_EQ_I64(test, desk_bench_refused(1, 1, 3, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
    CHECK_EQ_I64(test, desk_bench_refused(UINT64_MAX, UINT32_MAX, UINT16_MAX, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static void t_stored_added_with_extreme_fields_answers_with_them(ctest_t *test) {
    desk_answer expected = {.total = INT64_MIN, .counter = UINT32_MAX, .request = 255, .outcome = DESK_OUTCOME_ADDED};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_added(255, INT64_MIN, UINT32_MAX, true), EVTEST_OK);
    CHECK(test, desk_bench_only_output(DESK_ANSWER, &expected, sizeof expected));
}

static void t_stored_refused_with_an_extreme_counter_answers_with_it(ctest_t *test) {
    desk_answer expected = {.counter = UINT32_MAX, .request = 0, .outcome = DESK_OUTCOME_UNKNOWN};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(0, UINT32_MAX, COUNTS_REFUSED_UNKNOWN, true), EVTEST_OK);
    CHECK(test, desk_bench_only_output(DESK_ANSWER, &expected, sizeof expected));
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
    CHECK(test, desk_bench_only_output(DESK_ANSWER, &expected, sizeof expected));
}

static void t_after_extreme_stored_folds_state_holds_only_the_in_range_part(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK(test, fold_all_extremes());
    CHECK(test, desk_bench_bit(desk_bench_book()->seen, 255));
    CHECK(test, desk_bench_bit(desk_bench_book()->answered, 255));
    CHECK(test, !desk_bench_bit(desk_bench_book()->seen, 0));
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 1);
    CHECK_EQ_U64(test, desk_bench_roster()->presents[15], 1);
}

static void t_defect_stored_answer_with_nothing_waiting_wraps_waiting(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK(test, fold_answer_extreme(3, DESK_OUTCOME_ADDED));
    CHECK_EQ_U64(test, desk_bench_book()->waiting, UINT32_MAX);
}

CTEST_SUITE("desk_stored",
            {"stored_ask_fold_past_255_changes_nothing", t_stored_ask_fold_past_255_changes_nothing},
            {"stored_waiting_fold_past_255_changes_nothing", t_stored_waiting_fold_past_255_changes_nothing},
            {"stored_answer_fold_past_255_changes_nothing", t_stored_answer_fold_past_255_changes_nothing},
            {"stored_present_fold_outside_one_to_sixteen_changes_nothing",
             t_stored_present_fold_outside_one_to_sixteen_changes_nothing},
            {"stored_present_at_sixteen_with_extreme_fields_counts_once",
             t_stored_present_at_sixteen_with_extreme_fields_counts_once},
            {"stored_answer_outcomes_outside_1_to_5_mark_without_waiting",
             t_stored_answer_outcomes_outside_1_to_5_mark_without_waiting},
            {"stored_ask_past_255_is_delivered_without_output", t_stored_ask_past_255_is_delivered_without_output},
            {"stored_refused_with_a_reason_outside_one_and_two_answers_nothing",
             t_stored_refused_with_a_reason_outside_one_and_two_answers_nothing},
            {"stored_added_with_extreme_fields_answers_with_them", t_stored_added_with_extreme_fields_answers_with_them},
            {"stored_refused_with_an_extreme_counter_answers_with_it",
             t_stored_refused_with_an_extreme_counter_answers_with_it},
            {"after_extreme_stored_folds_a_fresh_ask_is_forwarded",
             t_after_extreme_stored_folds_a_fresh_ask_is_forwarded},
            {"after_extreme_stored_folds_a_seen_request_is_a_duplicate",
             t_after_extreme_stored_folds_a_seen_request_is_a_duplicate},
            {"after_extreme_stored_folds_state_holds_only_the_in_range_part",
             t_after_extreme_stored_folds_state_holds_only_the_in_range_part},
            {"defect_stored_answer_with_nothing_waiting_wraps_waiting",
             t_defect_stored_answer_with_nothing_waiting_wraps_waiting})
