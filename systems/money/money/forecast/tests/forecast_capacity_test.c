#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

static forecast_nights before;

static int32_t past_the_last(void) {
    return BENCH_NIGHT + FORECAST_CAP;
}

static void t_last_free_slot_is_accepted(ctest_t *test) {
    forecast_record put = bench_record(past_the_last(), BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP - 1, BENCH_NIGHT));
    CHECK(test, !forecast_full(bench_nights()));
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_FORECAST_SET);
    CHECK_EQ_U64(test, bench_nights()->n_nights, FORECAST_CAP);
    CHECK(test, forecast_full(bench_nights()));
    CHECK_EQ_I64(test, bench_nights()->record[FORECAST_CAP - 1].night, past_the_last());
}

static void t_new_night_when_full_is_refused_full_and_counted(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT - 1, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT));
    before = *bench_nights();
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_FORECAST_REJECTED);
    CHECK_EQ_U64(test, bench_reason_of(0), MONEY_FORECAST_REJECT_FULL);
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 1);
    CHECK_EQ_MEM(test, bench_nights()->record, sizeof before.record, before.record, sizeof before.record);
    CHECK_EQ_U64(test, bench_nights()->n_nights, FORECAST_CAP);
}

static void t_replace_is_accepted_when_full(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT + 500, BENCH_MADE + 1);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT));
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_FORECAST_SET);
    CHECK_EQ_U64(test, forecast_find(bench_nights(), BENCH_NIGHT + 500)->source, MONEY_FORECAST_HAND);
    CHECK_EQ_I64(test, forecast_find(bench_nights(), BENCH_NIGHT + 500)->made_utc, BENCH_MADE + 1);
    CHECK_EQ_U64(test, bench_nights()->n_nights, FORECAST_CAP);
}

static void t_older_beats_full_for_a_stored_night(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT + 3, BENCH_EXPECTED, BENCH_MADE - 1);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(BENCH_NIGHT + 3, MONEY_FORECAST_REJECT_OLDER));
}

static void t_a_cleared_night_when_full_frees_a_slot(ctest_t *test) {
    forecast_record put = bench_record(past_the_last(), BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT));
    CHECK(test, bench_clear(BENCH_NIGHT + 10));
    CHECK(test, !forecast_full(bench_nights()));
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_FORECAST_SET);
    CHECK(test, forecast_full(bench_nights()));
}

static void t_set_fact_without_room_is_counted_not_stored(ctest_t *test) {
    forecast_record record = bench_record(BENCH_NIGHT - 5, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, forecast_bench_fill(FORECAST_CAP, BENCH_NIGHT));
    before = *bench_nights();
    CHECK(test, bench_store(&record));
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 1);
    CHECK_EQ_MEM(test, bench_nights()->record, sizeof before.record, before.record, sizeof before.record);
    CHECK(test, forecast_find(bench_nights(), BENCH_NIGHT - 5) == NULL);
}

static bool ascending(const forecast_nights *nights) {
    for (uint32_t index = 1; index < nights->n_nights && index < FORECAST_CAP; index++) {
        if (nights->record[index - 1u].night >= nights->record[index].night) return false;
    }
    return true;
}

static void t_filling_through_the_handler_in_reverse_keeps_order(ctest_t *test) {
    uint32_t accepted = 0;
    CHECK(test, forecast_bench_open());
    for (int32_t step = 0; step < FORECAST_CAP; step++) {
        forecast_record put = bench_record(past_the_last() - step, 1000 + step, BENCH_MADE);
        CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
        if (forecast_bench_kind(0) == MONEY_FORECAST_SET) accepted++;
    }
    CHECK_EQ_U64(test, accepted, FORECAST_CAP);
    CHECK(test, forecast_full(bench_nights()));
    CHECK(test, ascending(bench_nights()));
    CHECK_EQ_I64(test, bench_nights()->record[0].night, BENCH_NIGHT + 1);
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 0);
}

CTEST_SUITE("forecast_capacity",
            {"last_free_slot_is_accepted", t_last_free_slot_is_accepted},
            {"new_night_when_full_is_refused_full_and_counted", t_new_night_when_full_is_refused_full_and_counted},
            {"replace_is_accepted_when_full", t_replace_is_accepted_when_full},
            {"older_beats_full_for_a_stored_night", t_older_beats_full_for_a_stored_night},
            {"a_cleared_night_when_full_frees_a_slot", t_a_cleared_night_when_full_frees_a_slot},
            {"set_fact_without_room_is_counted_not_stored", t_set_fact_without_room_is_counted_not_stored},
            {"filling_through_the_handler_in_reverse_keeps_order", t_filling_through_the_handler_in_reverse_keeps_order})
