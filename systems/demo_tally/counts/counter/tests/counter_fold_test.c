#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static bool fill_all_counters(int64_t base) {
    for (uint32_t counter = 1; counter <= COUNTS_COUNTERS; counter++)
        if (counter_bench_added(counter, base + counter, false) != EVTEST_OK) return false;
    return true;
}

static void check_untouched_except(ctest_t *test, const counter_totals *totals, uint32_t counter) {
    for (uint32_t index = 0; index < COUNTS_COUNTERS; index++)
        if (index + 1 != counter) CHECK_EQ_I64(test, totals->total[index], 0);
}

static void t_a_fresh_state_is_empty(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    check_untouched_except(test, totals, 0);
    CHECK_EQ_U64(test, totals->changes, 0);
}

static void t_fold_into_an_empty_state_sets_the_first_counter(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(1, 10, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[0], 10);
    CHECK_EQ_U64(test, totals->changes, 1);
    check_untouched_except(test, totals, 1);
}

static void t_fold_into_an_empty_state_sets_the_last_counter(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(64, -10, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[63], -10);
    CHECK_EQ_U64(test, totals->changes, 1);
    check_untouched_except(test, totals, 64);
}

static void t_fold_into_a_full_state_replaces_one_total(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK(test, fill_all_counters(100));
    CHECK_EQ_I64(test, counter_bench_added(33, -1, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[32], -1);
    CHECK_EQ_I64(test, totals->total[31], 132);
    CHECK_EQ_I64(test, totals->total[33], 134);
    CHECK_EQ_U64(test, totals->changes, 65);
}

static void t_a_full_state_holds_every_folded_total(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK(test, fill_all_counters(1000));
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    for (uint32_t index = 0; index < COUNTS_COUNTERS; index++) CHECK_EQ_I64(test, totals->total[index], 1001 + index);
    CHECK_EQ_U64(test, totals->changes, COUNTS_COUNTERS);
}

static void t_folding_the_same_total_twice_counts_two_changes(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(7, 3, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_added(7, 3, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[6], 3);
    CHECK_EQ_U64(test, totals->changes, 2);
}

static void t_fold_sets_the_total_at_both_value_limits(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(1, 5000, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_added(2, -5000, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[0], 5000);
    CHECK_EQ_I64(test, totals->total[1], -5000);
}

static void t_fold_one_past_a_value_limit_is_invalid_and_changes_nothing(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(1, 5001, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_added(1, -5001, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_added(65, 1, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_added(0, 1, false), EVTEST_INVALID);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, 0);
}

static void t_stored_fold_past_a_value_limit_is_applied(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(1, INT64_MAX, true), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_added(2, INT64_MIN, true), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[0], INT64_MAX);
    CHECK_EQ_I64(test, totals->total[1], INT64_MIN);
    CHECK_EQ_U64(test, totals->changes, 2);
}

static void t_stored_fold_of_a_counter_outside_the_array_changes_nothing(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK(test, fill_all_counters(0));
    CHECK_EQ_I64(test, counter_bench_added(0, 99, true), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_added(65, 99, true), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_added(UINT32_MAX, 99, true), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, COUNTS_COUNTERS);
    CHECK_EQ_I64(test, totals->total[0], 1);
    CHECK_EQ_I64(test, totals->total[63], 64);
}

static void t_stored_fold_of_a_counter_outside_the_array_on_an_empty_state(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(65, 99, true), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    check_untouched_except(test, totals, 0);
    CHECK_EQ_U64(test, totals->changes, 0);
}

static void t_other_kinds_are_not_folded(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1, .amount = 5};
    counts_refused refused = {.ticket = 1, .counter = 1, .reason = 1};
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_fold(COUNTS_ADD, &add, sizeof add, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_fold(COUNTS_REFUSED, &refused, sizeof refused, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, 0);
    check_untouched_except(test, totals, 0);
}

static void t_the_totals_selector_is_five_hundred_twenty_bytes(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, counter_bench_open());
    CHECK(test, evtest_state(counter_bench_get(), "counts.totals", &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, 520);
    CHECK(test, evtest_state(counter_bench_get(), "counts.nothing", &bytes) == NULL);
}

static void t_opening_again_empties_a_full_state(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK(test, fill_all_counters(10));
    CHECK(test, counter_bench_open());
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    check_untouched_except(test, totals, 0);
    CHECK_EQ_U64(test, totals->changes, 0);
}

CTEST_SUITE("counter_fold",
            {"a_fresh_state_is_empty", t_a_fresh_state_is_empty},
            {"fold_into_an_empty_state_sets_the_first_counter", t_fold_into_an_empty_state_sets_the_first_counter},
            {"fold_into_an_empty_state_sets_the_last_counter", t_fold_into_an_empty_state_sets_the_last_counter},
            {"fold_into_a_full_state_replaces_one_total", t_fold_into_a_full_state_replaces_one_total},
            {"a_full_state_holds_every_folded_total", t_a_full_state_holds_every_folded_total},
            {"folding_the_same_total_twice_counts_two_changes", t_folding_the_same_total_twice_counts_two_changes},
            {"fold_sets_the_total_at_both_value_limits", t_fold_sets_the_total_at_both_value_limits},
            {"fold_one_past_a_value_limit_is_invalid_and_changes_nothing",
             t_fold_one_past_a_value_limit_is_invalid_and_changes_nothing},
            {"stored_fold_past_a_value_limit_is_applied", t_stored_fold_past_a_value_limit_is_applied},
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_of_a_counter_outside_the_array_changes_nothing},
            {"stored_fold_outside_the_array_changes_nothing_when_empty",
             t_stored_fold_of_a_counter_outside_the_array_on_an_empty_state},
            {"other_kinds_are_not_folded", t_other_kinds_are_not_folded},
            {"the_totals_selector_is_five_hundred_twenty_bytes", t_the_totals_selector_is_five_hundred_twenty_bytes},
            {"opening_again_empties_a_full_state", t_opening_again_empties_a_full_state})
