#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static bool is_answer(counts_answered expected) {
    return counter_bench_only_answered(&expected);
}

static void check_total(ctest_t *test, uint32_t counter, int64_t total, uint64_t changes) {
    const counter_totals *totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[counter - 1u], total);
    CHECK_EQ_U64(test, totals->changes, changes);
}

static void t_an_add_answers_added_and_folds_the_total(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_ask_add(3, 5, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.total = 5, .counter = 3, .amount = 5, .outcome = COUNTS_OUTCOME_ADDED}));
    check_total(test, 3, 0, 0);
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    check_total(test, 3, 5, 1);
    CHECK_EQ_I64(test, counter_bench_ask_add(3, -20, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.total = -15, .counter = 3, .amount = -20, .outcome = COUNTS_OUTCOME_ADDED}));
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    check_total(test, 3, -15, 2);
}

static void t_an_add_to_the_last_counter_reaches_the_limit(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(64, 4000, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_ask_add(64, 1000, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.total = 5000, .counter = 64, .amount = 1000, .outcome = COUNTS_OUTCOME_ADDED}));
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    check_total(test, 64, 5000, 2);
}

static void t_an_add_past_the_limit_is_full_and_changes_nothing(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(5, 4500, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_ask_add(5, 1000, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.total = 4500, .counter = 5, .amount = 1000, .outcome = COUNTS_OUTCOME_FULL}));
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    check_total(test, 5, 4500, 1);
    CHECK_EQ_I64(test, counter_bench_added(6, -4500, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_ask_add(6, -1000, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.total = -4500, .counter = 6, .amount = -1000, .outcome = COUNTS_OUTCOME_FULL}));
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    check_total(test, 6, -4500, 2);
}

static void t_a_held_total_past_the_limit_is_broken(ctest_t *test) {
    static const int64_t held[] = {5001, -5001, INT64_MAX, INT64_MIN};
    CHECK(test, counter_bench_open());
    for (uint32_t index = 0; index < sizeof held / sizeof held[0]; index++) {
        CHECK_EQ_I64(test, counter_bench_added(2, held[index], true), EVTEST_OK);
        CHECK_EQ_I64(test, counter_bench_ask_add(2, held[index] > 0 ? -1000 : 1000, false), EVTEST_OK);
        CHECK(test, is_answer((counts_answered){.outcome = COUNTS_OUTCOME_BROKEN}));
        CHECK_EQ_I64(test, counter_bench_ask_show(2, false), EVTEST_OK);
        CHECK(test, is_answer((counts_answered){.outcome = COUNTS_OUTCOME_BROKEN}));
    }
}

static void t_a_show_answers_the_total(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(3, -8, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_ask_show(3, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.total = -8, .counter = 3, .outcome = COUNTS_OUTCOME_SHOWN}));
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    check_total(test, 3, -8, 1);
    CHECK_EQ_I64(test, counter_bench_ask_show(64, false), EVTEST_OK);
    CHECK(test, is_answer((counts_answered){.counter = 64, .outcome = COUNTS_OUTCOME_SHOWN}));
}

static void t_a_counter_out_of_range_is_broken(ctest_t *test) {
    static const uint32_t counters[] = {0, 65, 1000, UINT32_MAX};
    CHECK(test, counter_bench_open());
    for (uint32_t index = 0; index < sizeof counters / sizeof counters[0]; index++) {
        CHECK_EQ_I64(test, counter_bench_ask_add(counters[index], 1, true), EVTEST_OK);
        CHECK(test, is_answer((counts_answered){.outcome = COUNTS_OUTCOME_BROKEN}));
        CHECK_EQ_I64(test, counter_bench_ask_show(counters[index], true), EVTEST_OK);
        CHECK(test, is_answer((counts_answered){.outcome = COUNTS_OUTCOME_BROKEN}));
    }
}

static void t_an_amount_out_of_range_is_broken(ctest_t *test) {
    static const int32_t amounts[] = {1001, -1001, INT32_MAX, INT32_MIN};
    CHECK(test, counter_bench_open());
    for (uint32_t index = 0; index < sizeof amounts / sizeof amounts[0]; index++) {
        CHECK_EQ_I64(test, counter_bench_ask_add(3, amounts[index], true), EVTEST_OK);
        CHECK(test, is_answer((counts_answered){.outcome = COUNTS_OUTCOME_BROKEN}));
    }
    CHECK_EQ_I64(test, counter_bench_ask_add(3, 1001, false), EVTEST_INVALID);
}

CTEST_SUITE("counter_ask",
            {"an_add_answers_added_and_folds_the_total", t_an_add_answers_added_and_folds_the_total},
            {"an_add_to_the_last_counter_reaches_the_limit", t_an_add_to_the_last_counter_reaches_the_limit},
            {"an_add_past_the_limit_is_full_and_changes_nothing", t_an_add_past_the_limit_is_full_and_changes_nothing},
            {"a_held_total_past_the_limit_is_broken", t_a_held_total_past_the_limit_is_broken},
            {"a_show_answers_the_total", t_a_show_answers_the_total},
            {"a_counter_out_of_range_is_broken", t_a_counter_out_of_range_is_broken},
            {"an_amount_out_of_range_is_broken", t_an_amount_out_of_range_is_broken})
