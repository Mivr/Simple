#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static counts_answered answered_of(uint8_t outcome, uint32_t counter, int64_t total) {
    counts_answered answered = {.call = counter_bench_call(), .total = total, .counter = counter, .outcome = outcome};
    return answered;
}

static void check_no_change(ctest_t *test) {
    const counter_totals *totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, 0);
    for (uint32_t index = 0; index < COUNTS_COUNTERS; index++) CHECK_EQ_I64(test, totals->total[index], 0);
}

static void t_only_an_added_answer_changes_a_total(ctest_t *test) {
    static const uint8_t others[] = {0, COUNTS_OUTCOME_SHOWN, COUNTS_OUTCOME_FULL, COUNTS_OUTCOME_BAD_ARGUMENTS,
                                     COUNTS_OUTCOME_BROKEN, 6, 255};
    counts_answered answered;
    CHECK(test, counter_bench_open());
    for (uint32_t index = 0; index < sizeof others; index++) {
        answered = answered_of(others[index], 3, 77);
        CHECK_EQ_I64(test, counter_bench_answered(&answered, true), EVTEST_OK);
    }
    check_no_change(test);
    answered = answered_of(COUNTS_OUTCOME_ADDED, 3, 77);
    CHECK_EQ_I64(test, counter_bench_answered(&answered, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_totals()->total[2], 77);
    CHECK_EQ_U64(test, counter_bench_totals()->changes, 1);
}

static void t_an_added_answer_outside_the_totals_changes_nothing(ctest_t *test) {
    static const uint32_t counters[] = {0, 65, 1000, UINT32_MAX};
    counts_answered answered;
    CHECK(test, counter_bench_open());
    for (uint32_t index = 0; index < sizeof counters / sizeof counters[0]; index++) {
        answered = answered_of(COUNTS_OUTCOME_ADDED, counters[index], 5);
        CHECK_EQ_I64(test, counter_bench_answered(&answered, true), EVTEST_OK);
    }
    check_no_change(test);
}

static void t_an_added_answer_with_a_total_past_the_limit_changes_nothing(ctest_t *test) {
    static const int64_t totals[] = {5001, -5001, INT64_MAX, INT64_MIN};
    counts_answered answered;
    CHECK(test, counter_bench_open());
    for (uint32_t index = 0; index < sizeof totals / sizeof totals[0]; index++) {
        answered = answered_of(COUNTS_OUTCOME_ADDED, 3, totals[index]);
        CHECK_EQ_I64(test, counter_bench_answered(&answered, true), EVTEST_OK);
    }
    check_no_change(test);
}

static void t_an_added_answer_sets_both_limits_and_counts_each(ctest_t *test) {
    counts_answered high = answered_of(COUNTS_OUTCOME_ADDED, 1, 5000);
    counts_answered low = answered_of(COUNTS_OUTCOME_ADDED, 64, -5000);
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_answered(&high, true), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_answered(&low, true), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_totals()->total[0], 5000);
    CHECK_EQ_I64(test, counter_bench_totals()->total[63], -5000);
    CHECK_EQ_U64(test, counter_bench_totals()->changes, 2);
}

static void t_the_kiosks_add_is_unchanged(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 25, .counter = 3};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 25, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
    CHECK_EQ_I64(test, counter_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_totals()->total[2], 25);
    CHECK_EQ_I64(test, counter_bench_ask_show(3, false), EVTEST_OK);
    CHECK(test, counter_bench_only_answered(&(counts_answered){.total = 25, .counter = 3, .outcome = COUNTS_OUTCOME_SHOWN}));
}

static void t_an_ask_with_an_envelope_out_of_range_is_dropped(ctest_t *test) {
    counts_ask_show ask = {.call = counter_bench_call(), .counter = 3};
    CHECK(test, counter_bench_open());
    ask.call.ticket.caller = 0;
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ASK_SHOW, &ask, sizeof ask, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counter_bench_get()), 0);
    ask.call = counter_bench_call();
    ask.call.address.slot = 6;
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ASK_SHOW, &ask, sizeof ask, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counter_bench_get()), 0);
}

static void t_an_answer_is_folded_and_never_handled(ctest_t *test) {
    counts_answered answered = answered_of(COUNTS_OUTCOME_ADDED, 3, 5);
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ANSWERED, &answered, sizeof answered, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, evtest_output_count(counter_bench_get()), 0);
}

CTEST_SUITE("counter_answered",
            {"only_an_added_answer_changes_a_total", t_only_an_added_answer_changes_a_total},
            {"an_added_answer_outside_the_totals_changes_nothing", t_an_added_answer_outside_the_totals_changes_nothing},
            {"an_added_answer_with_a_total_past_the_limit_changes_nothing",
             t_an_added_answer_with_a_total_past_the_limit_changes_nothing},
            {"an_added_answer_sets_both_limits_and_counts_each", t_an_added_answer_sets_both_limits_and_counts_each},
            {"the_kiosks_add_is_unchanged", t_the_kiosks_add_is_unchanged},
            {"an_ask_with_an_envelope_out_of_range_is_dropped", t_an_ask_with_an_envelope_out_of_range_is_dropped},
            {"an_answer_is_folded_and_never_handled", t_an_answer_is_folded_and_never_handled})
