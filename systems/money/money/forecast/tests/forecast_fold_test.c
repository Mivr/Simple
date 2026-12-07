#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

static forecast_nights before;
static forecast_nights empty;

static void fill_four(void) {
    for (int32_t index = 0; index < 4; index++) {
        forecast_record record = bench_record(BENCH_NIGHT + index, 1000 + (int64_t)index, BENCH_MADE);
        (void)bench_store(&record);
    }
}

static void t_set_inserts_into_an_empty_table(ctest_t *test) {
    forecast_record record = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&record));
    CHECK_EQ_U64(test, bench_nights()->n_nights, 1);
    CHECK_EQ_MEM(test, &bench_nights()->record[0], sizeof record, &record, sizeof record);
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 0);
}

static void t_sets_keep_nights_ascending(ctest_t *test) {
    forecast_record late = bench_record(BENCH_NIGHT + 20, 30000, BENCH_MADE);
    forecast_record early = bench_record(BENCH_NIGHT, 10000, BENCH_MADE);
    forecast_record middle = bench_record(BENCH_NIGHT + 10, 20000, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&late) && bench_store(&early) && bench_store(&middle));
    CHECK_EQ_U64(test, bench_nights()->n_nights, 3);
    CHECK_EQ_I64(test, bench_nights()->record[0].night, BENCH_NIGHT);
    CHECK_EQ_I64(test, bench_nights()->record[1].night, BENCH_NIGHT + 10);
    CHECK_EQ_I64(test, bench_nights()->record[2].night, BENCH_NIGHT + 20);
    CHECK_EQ_I64(test, bench_nights()->record[1].expected_cents, 20000);
}

static void t_set_replaces_the_record_of_its_night(ctest_t *test) {
    forecast_record first = bench_record(BENCH_NIGHT, 10000, BENCH_MADE);
    forecast_record second = bench_every_part(BENCH_NIGHT, BENCH_MADE + 60);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&first) && bench_store(&second));
    CHECK_EQ_U64(test, bench_nights()->n_nights, 1);
    CHECK_EQ_MEM(test, &bench_nights()->record[0], sizeof second, &second, sizeof second);
}

static void t_same_set_twice_leaves_identical_bytes(ctest_t *test) {
    forecast_record record = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    forecast_record other = bench_record(BENCH_NIGHT + 1, 9000, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&other) && bench_store(&record));
    before = *bench_nights();
    CHECK(test, bench_store(&record));
    CHECK_EQ_MEM(test, bench_nights(), sizeof before, &before, sizeof before);
}

static void t_the_made_time_is_the_head_time_in_seconds(ctest_t *test) {
    forecast_record record = bench_record(BENCH_NIGHT, 10000, 0);
    CHECK(test, forecast_bench_open());
    record.made_utc = BENCH_MADE;
    CHECK(test, bench_store(&record));
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, BENCH_MADE);
    record.made_utc = 0;
    CHECK(test, bench_store(&record));
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, 0);
}

static void t_a_set_of_unknown_time_is_stored_with_made_zero(ctest_t *test) {
    forecast_record record = bench_record(BENCH_NIGHT, 10000, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store_at(&record, INT64_MIN));
    CHECK_EQ_U64(test, bench_nights()->n_nights, 1);
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, 0);
    CHECK(test, bench_store_at(&record, 1999999));
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, 1);
}

static void t_cleared_removes_the_night_and_keeps_order(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    fill_four();
    CHECK(test, bench_clear(BENCH_NIGHT + 1));
    CHECK_EQ_U64(test, bench_nights()->n_nights, 3);
    CHECK_EQ_I64(test, bench_nights()->record[0].night, BENCH_NIGHT);
    CHECK_EQ_I64(test, bench_nights()->record[1].night, BENCH_NIGHT + 2);
    CHECK_EQ_I64(test, bench_nights()->record[2].night, BENCH_NIGHT + 3);
    CHECK_EQ_I64(test, bench_nights()->record[3].night, 0);
}

static void t_cleared_of_an_unknown_night_changes_nothing(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    fill_four();
    before = *bench_nights();
    CHECK(test, bench_clear(BENCH_NIGHT + 7));
    CHECK(test, bench_clear(BENCH_NIGHT - 1));
    CHECK_EQ_MEM(test, bench_nights(), sizeof before, &before, sizeof before);
}

static void t_clearing_every_night_gives_the_empty_table(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    fill_four();
    for (int32_t index = 3; index >= 0; index--) CHECK(test, bench_clear(BENCH_NIGHT + index));
    CHECK_EQ_MEM(test, bench_nights(), sizeof empty, &empty, sizeof empty);
}

static void t_rejected_counts_and_changes_no_night(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    fill_four();
    before = *bench_nights();
    CHECK(test, forecast_bench_reject() && forecast_bench_reject());
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 2);
    CHECK_EQ_MEM(test, bench_nights()->record, sizeof before.record, before.record, sizeof before.record);
    CHECK_EQ_U64(test, bench_nights()->n_nights, 4);
}

static void t_rejected_count_saturates(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    before = empty;
    before.n_rejected = UINT32_MAX;
    CHECK(test, forecast_bench_preset(&before));
    CHECK(test, forecast_bench_reject());
    CHECK_EQ_U64(test, bench_nights()->n_rejected, UINT32_MAX);
}

static void t_commands_and_other_kinds_change_nothing(ctest_t *test) {
    forecast_record record = bench_record(BENCH_NIGHT, 10000, BENCH_MADE);
    money_forecast_put put = bench_put_of(&record);
    evtest_event event = {.kind = MONEY_FORECAST_PUT, .len = sizeof put, .payload = &put, .time_us = 1, .stored = true};
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, evtest_kit_fold(forecast_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_nights(), sizeof empty, &empty, sizeof empty);
}

CTEST_SUITE("forecast_fold",
            {"set_inserts_into_an_empty_table", t_set_inserts_into_an_empty_table},
            {"sets_keep_nights_ascending", t_sets_keep_nights_ascending},
            {"set_replaces_the_record_of_its_night", t_set_replaces_the_record_of_its_night},
            {"same_set_twice_leaves_identical_bytes", t_same_set_twice_leaves_identical_bytes},
            {"the_made_time_is_the_head_time_in_seconds", t_the_made_time_is_the_head_time_in_seconds},
            {"a_set_of_unknown_time_is_stored_with_made_zero", t_a_set_of_unknown_time_is_stored_with_made_zero},
            {"cleared_removes_the_night_and_keeps_order", t_cleared_removes_the_night_and_keeps_order},
            {"cleared_of_an_unknown_night_changes_nothing", t_cleared_of_an_unknown_night_changes_nothing},
            {"clearing_every_night_gives_the_empty_table", t_clearing_every_night_gives_the_empty_table},
            {"rejected_counts_and_changes_no_night", t_rejected_counts_and_changes_no_night},
            {"rejected_count_saturates", t_rejected_count_saturates},
            {"commands_and_other_kinds_change_nothing", t_commands_and_other_kinds_change_nothing})
