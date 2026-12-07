#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

static void fill_every_other_night(uint32_t nights) {
    for (uint32_t index = 0; index < nights; index++) {
        forecast_record record = bench_record(BENCH_NIGHT + 2 * (int32_t)index, 7000 + index, BENCH_MADE);
        (void)bench_store(&record);
    }
}

static void t_night_finds_every_stored_record(ctest_t *test) {
    unsigned found = 0;
    CHECK(test, forecast_bench_open());
    fill_every_other_night(9);
    for (uint32_t index = 0; index < 9; index++) {
        const forecast_record *record = forecast_find(bench_nights(), BENCH_NIGHT + 2 * (int32_t)index);
        if (record == &bench_nights()->record[index] && record->expected_cents == 7000 + index) found++;
    }
    CHECK_EQ_U64(test, found, 9);
}

static void t_night_without_forecast_is_null(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    fill_every_other_night(5);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT - 1) == NULL);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT + 1) == NULL);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT + 7) == NULL);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT + 9) == NULL);
    CHECK(test, forecast_find(bench_nights(), 0) == NULL);
}

static void t_empty_table_has_no_night(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT) == NULL);
    CHECK(test, forecast_find(bench_nights(), 0) == NULL);
    CHECK_EQ_U64(test, forecast_stored(bench_nights()), 0);
}

static void t_full_only_at_the_capacity(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    CHECK(test, !forecast_full(bench_nights()));
    CHECK(test, forecast_bench_fill(FORECAST_CAP - 1, BENCH_NIGHT));
    CHECK(test, !forecast_full(bench_nights()));
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT - 1));
    CHECK(test, forecast_full(bench_nights()));
    CHECK_EQ_I64(test, forecast_find(bench_nights(), BENCH_NIGHT - 1)->night, BENCH_NIGHT - 1);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT + FORECAST_CAP - 2) != NULL);
}

static void t_a_stored_count_past_the_capacity_is_read_as_the_capacity(ctest_t *test) {
    static forecast_nights preset;
    CHECK(test, forecast_bench_open());
    memset(&preset, 0, sizeof preset);
    for (int32_t index = 0; index < FORECAST_CAP; index++) preset.record[index].night = BENCH_NIGHT + index;
    preset.n_nights = UINT32_MAX;
    CHECK(test, forecast_bench_preset(&preset));
    CHECK_EQ_U64(test, forecast_stored(bench_nights()), FORECAST_CAP);
    CHECK(test, forecast_full(bench_nights()));
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT + FORECAST_CAP - 1) != NULL);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT + FORECAST_CAP) == NULL);
}

CTEST_SUITE("forecast_select",
            {"night_finds_every_stored_record", t_night_finds_every_stored_record},
            {"night_without_forecast_is_null", t_night_without_forecast_is_null},
            {"empty_table_has_no_night", t_empty_table_has_no_night},
            {"full_only_at_the_capacity", t_full_only_at_the_capacity},
            {"a_stored_count_past_the_capacity_is_read_as_the_capacity",
             t_a_stored_count_past_the_capacity_is_read_as_the_capacity})
