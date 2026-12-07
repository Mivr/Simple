#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

enum { MICROS = 1000000 };

static forecast_nights before;
static forecast_nights preset;

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    forecast_record outside = bench_record(INT32_MAX, INT64_MAX, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT));
    before = *bench_nights();
    CHECK(test, bench_store(&outside));
    outside.night = INT32_MIN;
    outside.low_cents = INT64_MIN;
    CHECK(test, bench_store(&outside));
    CHECK_EQ_U64(test, bench_nights()->n_rejected, before.n_rejected + 2u);
    before.n_rejected += 2u;
    CHECK_EQ_MEM(test, bench_nights(), sizeof before, &before, sizeof before);
    CHECK(test, bench_clear(INT32_MAX) && bench_clear(INT32_MIN) && bench_clear(0));
    CHECK_EQ_MEM(test, bench_nights(), sizeof before, &before, sizeof before);
}

static void t_a_put_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT + 5000, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(3, BENCH_NIGHT));
    preset = *bench_nights();
    preset.n_nights = UINT32_MAX;
    CHECK(test, forecast_bench_preset(&preset));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT + 5000, MONEY_FORECAST_REJECT_FULL));
    preset.n_nights = FORECAST_CAP + 1u;
    CHECK(test, forecast_bench_preset(&preset));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT + 5000, MONEY_FORECAST_REJECT_FULL));
}

static void t_a_stored_count_of_1023_still_takes_the_last_night(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT + FORECAST_CAP, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP - 1, BENCH_NIGHT));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_FORECAST_SET);
}

static void t_a_sum_of_extreme_parts_is_refused_without_overflow(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    money_forecast_put sent = bench_put_of(&put);
    CHECK(test, forecast_bench_open());
    sent.bar_cents = INT64_MAX;
    sent.door_cents = INT64_MAX;
    CHECK_EQ_I64(test, forecast_bench_put(&sent, (int64_t)BENCH_MADE * MICROS, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT, FORECAST_REJECT_BAD_AMOUNT));
    sent.bar_cents = INT64_MIN;
    sent.door_cents = INT64_MIN;
    CHECK_EQ_I64(test, forecast_bench_put(&sent, (int64_t)BENCH_MADE * MICROS, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT, FORECAST_REJECT_BAD_AMOUNT));
}

static void t_a_stored_record_with_extreme_fields_is_replaced_by_a_put(ctest_t *test) {
    forecast_record stored = bench_record(BENCH_NIGHT, INT64_MAX, INT64_MAX / MICROS);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    bench_answer answer = {.outcome = MONEY_OUTCOME_CHANGED, .night = BENCH_NIGHT, .replaced = &stored};
    CHECK(test, forecast_bench_open());
    stored.has = 0xFF;
    stored.source = 0xFF;
    stored.low_cents = INT64_MIN;
    CHECK(test, bench_store(&stored));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT, MONEY_FORECAST_REJECT_OLDER));
    stored.made_utc = 1;
    CHECK(test, bench_store(&stored));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_is_answered(1, &answer));
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    forecast_record hand = bench_every_part(BENCH_NIGHT + 3, BENCH_MADE);
    forecast_record bad = bench_record(BENCH_NIGHT, -1, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&hand, true), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_at(&bad, true), EVTEST_OK);
    CHECK(test, bench_clear(BENCH_NIGHT + 9));
    CHECK_EQ_I64(test, bench_put_at(&hand, true), EVTEST_OK);
    before = *bench_nights();
    CHECK_EQ_I64(test, evtest_kit_refold(forecast_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_nights(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, before.n_nights, 1);
    CHECK_EQ_U64(test, before.n_rejected, 1);
}

static void t_a_refused_step_changes_nothing(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    before = *bench_nights();
    forecast_bench_refusing(true);
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_REFUSED);
    CHECK_EQ_MEM(test, bench_nights(), sizeof before, &before, sizeof before);
    forecast_bench_refusing(false);
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_nights()->n_nights, 1);
    CHECK_EQ_U64(test, bench_nights()->record[0].source, MONEY_FORECAST_HAND);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE + 100);
    forecast_record older = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE + 50);
    forecast_record other = bench_record(BENCH_NIGHT + 1, BENCH_EXPECTED, BENCH_MADE + 50);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    CHECK_EQ_I64(test, bench_put_at(&older, true), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT, MONEY_FORECAST_REJECT_OLDER));
    CHECK_EQ_I64(test, bench_put_at(&other, true), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_FORECAST_SET);
    CHECK_EQ_U64(test, bench_nights()->n_nights, 2);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    money_forecast_put sent = bench_put_of(&put);
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, forecast_bench_put(&sent, INT64_MIN, true), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT, MONEY_FORECAST_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, bench_nights()->n_nights, 0);
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 1);
}

CTEST_SUITE("forecast_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"a_put_on_a_stored_count_past_the_limit_is_refused_full",
             t_a_put_on_a_stored_count_past_the_limit_is_refused_full},
            {"a_stored_count_of_1023_still_takes_the_last_night", t_a_stored_count_of_1023_still_takes_the_last_night},
            {"a_sum_of_extreme_parts_is_refused_without_overflow", t_a_sum_of_extreme_parts_is_refused_without_overflow},
            {"a_stored_record_with_extreme_fields_is_replaced_by_a_put",
             t_a_stored_record_with_extreme_fields_is_replaced_by_a_put},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"a_refused_step_changes_nothing", t_a_refused_step_changes_nothing},
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it})
