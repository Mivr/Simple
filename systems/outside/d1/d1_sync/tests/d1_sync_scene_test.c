#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { WARM = BENCH_NOW + 10, STEADY_END = BENCH_NOW + 7810, EDITED_TAG = 9, EDIT_AT = BENCH_NOW + 30 };

static bool cold_start(void) {
    if (!d1_sync_scene_open()) return false;
    scene_run(BENCH_NOW, WARM, NULL);
    return scene_count() == 5;
}

static const d1_sync_sync *state(void) {
    return scene_state();
}

static void t_the_first_call_reads_the_reservation_table_from_its_start(ctest_t *test) {
    d1_arg_changed arg;
    CHECK(test, d1_sync_scene_open());
    scene_run(BENCH_NOW, BENCH_NOW + 2, NULL);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(0, 0), D1_OP_RESV_CHANGED);
    memcpy(&arg, scene_nth_from(0, 0)->arg, sizeof arg);
    CHECK_EQ_I64(test, arg.from_ms, 0);
    CHECK_EQ_U64(test, arg.page, 0);
    CHECK_EQ_U64(test, d1_sync_scene_op_from(0, 1), D1_OP_RESV_CHANGED);
    memcpy(&arg, scene_nth_from(0, 1)->arg, sizeof arg);
    CHECK_EQ_U64(test, arg.page, 1);
    CHECK_EQ_I64(test, arg.from_ms, scene_row_ms(D1_SYNC_RESV_PAGE));
    CHECK_EQ_I64(test, scene_nth_from(0, 1)->at_utc, BENCH_NOW + 1);
}

static void t_a_cold_start_pulls_every_stream_one_call_per_tick(ctest_t *test) {
    static const uint16_t expected[] = {D1_OP_RESV_CHANGED, D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES,
                                        D1_OP_RESV_MISSING};
    d1_arg_missing missing;
    CHECK(test, cold_start());
    for (uint32_t index = 0; index < 5; index++) {
        CHECK_EQ_U64(test, d1_sync_scene_op_from(0, index), expected[index]);
        CHECK_EQ_I64(test, scene_nth_from(0, index)->at_utc, BENCH_NOW + (int64_t)index);
    }
    memcpy(&missing, scene_nth_from(0, 4)->arg, sizeof missing);
    CHECK_EQ_U64(test, missing.count, SCENE_ROWS);
    CHECK_EQ_U64(test, missing.from_lowest, 1);
    CHECK_EQ_U64(test, d1_sync_scene_most_in_window(D1_SYNC_OPERATION_NONE, 1), 1);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
}

static uint32_t due(uint8_t stream) {
    return state()->left_s[D1_SYNC_COUNT_DUE + stream];
}

static void t_the_full_first_pull_counts_as_the_hourly_reconcile(ctest_t *test) {
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_sync_scene_open());
    scene_run(BENCH_NOW, BENCH_NOW + 5, NULL);
    d1_sync_bench_id(SCENE_ROWS, last);
    CHECK_EQ_I64(test, state()->cursor_ms, scene_row_ms(SCENE_ROWS));
    CHECK(test, memcmp(state()->cursor_id, last, sizeof last) == 0);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_ALL, BENCH_NOW, BENCH_NOW + 5), 0);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_ALL), D1_SYNC_RECONCILE_PERIOD_S - 2);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_MISSING), D1_SYNC_RECONCILE_PERIOD_S);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_CHANGED), D1_SYNC_RESV_PERIOD_S - 2);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_EVENTS), D1_SYNC_CALENDAR_PERIOD_S - 1);
    CHECK_EQ_U64(test, state()->configured, 1);
    CHECK_EQ_U64(test, state()->streak, 0);
}

static void t_steady_state_reads_each_stream_once_a_period(ctest_t *test) {
    CHECK(test, cold_start());
    scene_run(WARM, STEADY_END, NULL);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_CHANGED, WARM, STEADY_END), 128);
    CHECK_EQ_U64(test, scene_between(D1_OP_EVENTS, WARM, STEADY_END), 12);
    CHECK_EQ_U64(test, scene_between(D1_OP_SERIES, WARM, STEADY_END), 12);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_ALL, WARM, STEADY_END), 4);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_MISSING, WARM, STEADY_END), 2);
    CHECK_EQ_U64(test, d1_sync_scene_most_in_window(D1_SYNC_OPERATION_NONE, 1), 1);
}

static void t_an_outside_edit_reaches_the_mirror_within_a_minute(ctest_t *test) {
    uint8_t identity[D1_ID_BYTES];
    const outside_venue_record *record;
    CHECK(test, cold_start());
    scene_world()->row_ms[EDITED_TAG] = (int64_t)EDIT_AT * 1000;
    scene_run(WARM, EDIT_AT + 60, NULL);
    d1_sync_bench_id(EDITED_TAG, identity);
    record = outside_venue_record_of(bench_venue(), identity);
    CHECK(test, record != NULL);
    CHECK_EQ_I64(test, record == NULL ? 0 : record->core.updated_utc, EDIT_AT);
    CHECK_EQ_I64(test, state()->cursor_ms, (int64_t)EDIT_AT * 1000);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_CHANGED, WARM, EDIT_AT + 60), 1);
}

static void t_an_empty_site_still_completes_every_pull(ctest_t *test) {
    CHECK(test, d1_sync_scene_open());
    scene_world()->rows = 0;
    scene_world()->calendar = 0;
    scene_run(BENCH_NOW, WARM, NULL);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_CHANGED, BENCH_NOW, WARM), 1);
    CHECK_EQ_U64(test, scene_between(D1_OP_EVENTS, BENCH_NOW, WARM), 1);
    CHECK_EQ_U64(test, scene_between(D1_OP_SERIES, BENCH_NOW, WARM), 1);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_ALL, BENCH_NOW, WARM), 0);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_MISSING, BENCH_NOW, WARM), 0);
    for (uint8_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        CHECK_EQ_U64(test, state()->stream[stream].going, D1_SYNC_GOING_NO);
    }
    CHECK_EQ_U64(test, state()->configured, 1);
}

CTEST_SUITE("d1_sync_scene",
            {"the_first_call_reads_the_reservation_table_from_its_start",
             t_the_first_call_reads_the_reservation_table_from_its_start},
            {"a_cold_start_pulls_every_stream_one_call_per_tick", t_a_cold_start_pulls_every_stream_one_call_per_tick},
            {"the_full_first_pull_counts_as_the_hourly_reconcile",
             t_the_full_first_pull_counts_as_the_hourly_reconcile},
            {"steady_state_reads_each_stream_once_a_period", t_steady_state_reads_each_stream_once_a_period},
            {"an_outside_edit_reaches_the_mirror_within_a_minute",
             t_an_outside_edit_reaches_the_mirror_within_a_minute},
            {"an_empty_site_still_completes_every_pull", t_an_empty_site_still_completes_every_pull})
