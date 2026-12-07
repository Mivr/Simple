#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static bool start_with(uint32_t counter, int64_t total) {
    return counter_bench_open() && counter_bench_added(counter, total, false) == EVTEST_OK;
}

static void check_confirmed(ctest_t *test, uint32_t counter, int64_t total) {
    counts_added expected = {.ticket = 7, .total = total, .counter = counter};
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void check_refusal(ctest_t *test, uint32_t counter, uint16_t reason) {
    counts_refused expected = {.ticket = 7, .counter = counter, .reason = reason};
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_add_to_counter_one_confirms(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(1, 9, false), EVTEST_OK);
    check_confirmed(test, 1, 9);
}

static void t_add_to_counter_sixty_four_confirms(ctest_t *test) {
    CHECK(test, start_with(64, 30));
    CHECK_EQ_I64(test, counter_bench_add(64, 12, false), EVTEST_OK);
    check_confirmed(test, 64, 42);
}

static void t_add_to_counter_one_thousand_is_refused_unknown(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(1000, 1, false), EVTEST_OK);
    check_refusal(test, 1000, COUNTS_REFUSED_UNKNOWN);
}

static void t_add_to_counter_past_the_range_is_invalid(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(0, 1, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_add(1001, 1, false), EVTEST_INVALID);
    CHECK_EQ_U64(test, evtest_output_count(counter_bench_get()), 0);
}

static void t_stored_add_to_counter_past_the_range_is_refused_unknown(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(1001, 1, true), EVTEST_OK);
    check_refusal(test, 1001, COUNTS_REFUSED_UNKNOWN);
    CHECK_EQ_I64(test, counter_bench_add(UINT32_MAX, 1, true), EVTEST_OK);
    check_refusal(test, UINT32_MAX, COUNTS_REFUSED_UNKNOWN);
}

static void t_total_reaches_the_upper_limit_exactly(ctest_t *test) {
    CHECK(test, start_with(4, 4999));
    CHECK_EQ_I64(test, counter_bench_add(4, 1, false), EVTEST_OK);
    check_confirmed(test, 4, 5000);
}

static void t_total_one_past_the_upper_limit_is_refused_full(ctest_t *test) {
    CHECK(test, start_with(4, 5000));
    CHECK_EQ_I64(test, counter_bench_add(4, 1, false), EVTEST_OK);
    check_refusal(test, 4, COUNTS_REFUSED_FULL);
}

static void t_total_reaches_the_lower_limit_exactly(ctest_t *test) {
    CHECK(test, start_with(4, -4999));
    CHECK_EQ_I64(test, counter_bench_add(4, -1, false), EVTEST_OK);
    check_confirmed(test, 4, -5000);
}

static void t_total_one_past_the_lower_limit_is_refused_full(ctest_t *test) {
    CHECK(test, start_with(4, -5000));
    CHECK_EQ_I64(test, counter_bench_add(4, -1, false), EVTEST_OK);
    check_refusal(test, 4, COUNTS_REFUSED_FULL);
}

static void t_a_full_counter_accepts_an_amount_that_lowers_it(ctest_t *test) {
    CHECK(test, start_with(9, 5000));
    CHECK_EQ_I64(test, counter_bench_add(9, -1000, false), EVTEST_OK);
    check_confirmed(test, 9, 4000);
}

static void t_amount_at_both_range_limits_is_accepted(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(2, 1000, false), EVTEST_OK);
    check_confirmed(test, 2, 1000);
    CHECK_EQ_I64(test, counter_bench_add(2, -1000, false), EVTEST_OK);
    check_confirmed(test, 2, -1000);
}

static void t_amount_one_past_either_range_limit_is_invalid(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(2, 1001, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_add(2, -1001, false), EVTEST_INVALID);
}

static void t_stored_extreme_amounts_are_refused_full(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(2, INT32_MAX, true), EVTEST_OK);
    check_refusal(test, 2, COUNTS_REFUSED_FULL);
    CHECK_EQ_I64(test, counter_bench_add(2, INT32_MIN, true), EVTEST_OK);
    check_refusal(test, 2, COUNTS_REFUSED_FULL);
}

static void t_zero_amount_confirms_the_unchanged_total(ctest_t *test) {
    CHECK(test, start_with(6, -77));
    CHECK_EQ_I64(test, counter_bench_add(6, 0, false), EVTEST_OK);
    check_confirmed(test, 6, -77);
}

static void t_add_reads_only_its_own_counter(ctest_t *test) {
    CHECK(test, start_with(2, 100));
    CHECK_EQ_I64(test, counter_bench_added(4, 200, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(3, 5, false), EVTEST_OK);
    check_confirmed(test, 3, 5);
}

static void t_stored_folded_total_past_the_limit_refuses_any_add_that_keeps_it_there(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(8, 9000, true), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(8, -1000, false), EVTEST_OK);
    check_refusal(test, 8, COUNTS_REFUSED_FULL);
}

static void t_ticket_is_echoed_in_full(ctest_t *test) {
    counts_add add = {.ticket = UINT64_MAX, .counter = 5, .amount = 1};
    counts_added expected = {.ticket = UINT64_MAX, .total = 1, .counter = 5};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, &add, sizeof add, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

typedef struct stored_case {
    int64_t held;
    int32_t amount;
} stored_case;

static void check_full_refusal_bytes(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                             0x09, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, expected}));
}

static void check_stored_case(ctest_t *test, const stored_case *current) {
    static counter_totals before;
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(9, current->held, true), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    before = *totals;
    CHECK_EQ_I64(test, counter_bench_add(9, current->amount, false), EVTEST_OK);
    check_full_refusal_bytes(test);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL && memcmp(totals, &before, sizeof before) == 0);
}

static void t_add_to_a_stored_total_past_the_limit_is_refused_full(ctest_t *test) {
    static const stored_case cases[] = {
        {INT64_MAX, 1}, {INT64_MAX, 1000}, {INT64_MIN, -1}, {INT64_MIN, -1000},
        {INT64_MAX, -1000}, {INT64_MIN, 1000},
        {COUNTS_TOTAL_LIMIT + 1, -1}, {COUNTS_TOTAL_LIMIT + 1, -1000}, {-COUNTS_TOTAL_LIMIT - 1, 1},
        {-COUNTS_TOTAL_LIMIT - 1, 1000}, {COUNTS_TOTAL_LIMIT + 1, 1}, {-COUNTS_TOTAL_LIMIT - 1, -1},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check_stored_case(test, &cases[index]);
}

CTEST_SUITE("counter_edges",
            {"add_to_counter_one_confirms", t_add_to_counter_one_confirms},
            {"add_to_counter_sixty_four_confirms", t_add_to_counter_sixty_four_confirms},
            {"add_to_counter_one_thousand_is_refused_unknown", t_add_to_counter_one_thousand_is_refused_unknown},
            {"add_to_counter_past_the_range_is_invalid", t_add_to_counter_past_the_range_is_invalid},
            {"stored_add_to_counter_past_the_range_is_refused_unknown",
             t_stored_add_to_counter_past_the_range_is_refused_unknown},
            {"total_reaches_the_upper_limit_exactly", t_total_reaches_the_upper_limit_exactly},
            {"total_one_past_the_upper_limit_is_refused_full", t_total_one_past_the_upper_limit_is_refused_full},
            {"total_reaches_the_lower_limit_exactly", t_total_reaches_the_lower_limit_exactly},
            {"total_one_past_the_lower_limit_is_refused_full", t_total_one_past_the_lower_limit_is_refused_full},
            {"a_full_counter_accepts_an_amount_that_lowers_it", t_a_full_counter_accepts_an_amount_that_lowers_it},
            {"amount_at_both_range_limits_is_accepted", t_amount_at_both_range_limits_is_accepted},
            {"amount_one_past_either_range_limit_is_invalid", t_amount_one_past_either_range_limit_is_invalid},
            {"stored_extreme_amounts_are_refused_full", t_stored_extreme_amounts_are_refused_full},
            {"zero_amount_confirms_the_unchanged_total", t_zero_amount_confirms_the_unchanged_total},
            {"add_reads_only_its_own_counter", t_add_reads_only_its_own_counter},
            {"stored_folded_total_past_the_limit_refuses_a_lowering_add",
             t_stored_folded_total_past_the_limit_refuses_any_add_that_keeps_it_there},
            {"ticket_is_echoed_in_full", t_ticket_is_echoed_in_full},
            {"add_to_a_stored_total_past_the_limit_is_refused_full",
             t_add_to_a_stored_total_past_the_limit_is_refused_full})
