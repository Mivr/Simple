#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static void t_add_to_empty_counter_confirms_amount(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 25, .counter = 3};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 25, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void t_add_builds_on_folded_total(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 15, .counter = 3};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(3, 40, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(3, -25, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void t_add_to_counter_past_64_is_refused_unknown(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 65, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(65, 1, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_add_past_total_limit_is_refused_full(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 2, .reason = COUNTS_REFUSED_FULL};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(2, COUNTS_TOTAL_LIMIT, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(2, 1, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_folded_added_sets_total(ctest_t *test) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(5, -12, false), EVTEST_OK);
    totals = evtest_state(counter_bench_get(), "counts.totals", &bytes);
    CHECK(test, totals != NULL && bytes == sizeof(counter_totals));
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[4], -12);
    CHECK_EQ_U64(test, totals->changes, 1);
}

static void t_add_with_counter_zero_is_invalid(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(0, 1, false), EVTEST_INVALID);
}

static void t_stored_add_with_counter_zero_is_refused_unknown(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 0, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(0, 1, true), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_stored_added_past_64_changes_nothing(ctest_t *test) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(500, 7, true), EVTEST_OK);
    totals = evtest_state(counter_bench_get(), "counts.totals", &bytes);
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, 0);
}

CTEST_SUITE("counter",
            {"add_to_empty_counter_confirms_amount", t_add_to_empty_counter_confirms_amount},
            {"add_builds_on_folded_total", t_add_builds_on_folded_total},
            {"add_to_counter_past_64_is_refused_unknown", t_add_to_counter_past_64_is_refused_unknown},
            {"add_past_total_limit_is_refused_full", t_add_past_total_limit_is_refused_full},
            {"folded_added_sets_total", t_folded_added_sets_total},
            {"add_with_counter_zero_is_invalid", t_add_with_counter_zero_is_invalid},
            {"stored_add_with_counter_zero_is_refused_unknown", t_stored_add_with_counter_zero_is_refused_unknown},
            {"stored_added_past_64_changes_nothing", t_stored_added_past_64_changes_nothing})
