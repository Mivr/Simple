#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { ROWS = 30, EVENT_TAG = 200, SERIES_TAG = 210, HOUR = 3600 };

static int64_t row_time(uint8_t tag) {
    return DFX_NOW - 86400 + (int64_t)tag * 60;
}

static void site(void) {
    uint8_t tag;
    for (tag = 1; tag <= ROWS; tag++) (void)dfx_row(tag, row_time(tag));
    dfx_event(EVENT_TAG);
    dfx_series(SERIES_TAG);
}

static bool cold_start(void) {
    if (!dfx_open()) return false;
    site();
    return dfx_tick(DFX_NOW);
}

static uint16_t op_at(size_t index) {
    const dfx_call_t *call = dfx_call_at(index);
    return call == NULL ? 0 : call->operation;
}

static void t_the_first_call_reads_the_reservation_table_from_its_start(ctest_t *t) {
    d1_arg_changed_t arg;
    CHECK(t, cold_start());
    CHECK_EQ_U64(t, op_at(0), D1_OP_RESV_CHANGED);
    memcpy(&arg, dfx_call_at(0)->arg, sizeof arg);
    CHECK_EQ_I64(t, arg.from_ms, 0);
    CHECK_EQ_U64(t, arg.page, 0);
    CHECK_EQ_U64(t, op_at(1), D1_OP_RESV_CHANGED);
    memcpy(&arg, dfx_call_at(1)->arg, sizeof arg);
    CHECK_EQ_U64(t, arg.page, 1);
    CHECK_EQ_I64(t, arg.from_ms, row_time(25) * 1000);
}

static void t_a_cold_start_chains_every_pull_in_one_instant(ctest_t *t) {
    static const uint16_t expected[] = {D1_OP_RESV_CHANGED, D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES,
                                        D1_OP_RESV_MISSING};
    size_t index;
    CHECK(t, cold_start());
    CHECK_EQ_U64(t, dfx_site.n_calls, sizeof expected / sizeof expected[0]);
    for (index = 0; index < sizeof expected / sizeof expected[0]; index++) {
        CHECK_EQ_U64(t, op_at(index), expected[index]);
    }
    CHECK_EQ_U64(t, dfx_resv()->n_records, ROWS);
    CHECK_EQ_U64(t, dfx_cal()->n_events, 1);
    CHECK_EQ_U64(t, dfx_cal()->n_series, 1);
    CHECK(t, dfx_quiet());
}

static void t_the_full_first_pull_counts_as_the_hourly_reconcile(ctest_t *t) {
    const d1sync_slice_t *sync;
    uint8_t last[16];
    CHECK(t, cold_start());
    sync = dfx_sync();
    dfx_id(ROWS, last);
    CHECK_EQ_I64(t, sync->cursor.k_ms, row_time(ROWS) * 1000);
    CHECK_EQ_MEM(t, sync->cursor.id, 16, last, 16);
    CHECK_EQ_I64(t, sync->run.stream[D1_STREAM_RESV_ALL].done_utc, DFX_NOW);
    CHECK_EQ_I64(t, sync->run.stream[D1_STREAM_RESV_ALL].due_utc, DFX_NOW + HOUR);
    CHECK_EQ_I64(t, sync->run.stream[D1_STREAM_RESV_MISSING].due_utc, DFX_NOW + HOUR);
    CHECK_EQ_I64(t, sync->run.stream[D1_STREAM_RESV_CHANGED].due_utc, DFX_NOW + D1_RESV_PERIOD_S);
    CHECK_EQ_I64(t, sync->run.stream[D1_STREAM_EVENTS].due_utc, DFX_NOW + D1_CALENDAR_PERIOD_S);
    CHECK_EQ_I64(t, sync->run.last_ok_utc, DFX_NOW);
    CHECK_EQ_U64(t, sync->run.configured, 1);
    CHECK_EQ_U64(t, sync->run.call, 0);
}

static void t_steady_state_pulls_append_nothing(ctest_t *t) {
    size_t facts;
    CHECK(t, cold_start());
    facts = dfx_facts();
    (void)dfx_ticks(DFX_NOW + 10, DFX_NOW + 7810, 10);
    CHECK_EQ_U64(t, dfx_facts(), facts);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_RESV_CHANGED, DFX_NOW + 1, DFX_NOW + 7810), 130);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_EVENTS, DFX_NOW + 1, DFX_NOW + 7810), 13);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_SERIES, DFX_NOW + 1, DFX_NOW + 7810), 13);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_RESV_ALL, DFX_NOW + 1, DFX_NOW + 7810), 4);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_RESV_MISSING, DFX_NOW + 1, DFX_NOW + 7810), 2);
    CHECK(t, dfx_quiet());
}

static void t_an_outside_edit_reaches_the_mirror_within_a_minute(ctest_t *t) {
    resv_view_t view;
    uint8_t id_bytes[16];
    dfx_row_t *row;
    CHECK(t, cold_start());
    row = dfx_find(9);
    CHECK(t, row != NULL);
    if (row == NULL) return;
    row->core.party = 5;
    row->updated_ms = ((int64_t)DFX_NOW + 30) * 1000;
    (void)dfx_ticks(DFX_NOW + 10, DFX_NOW + 70, 10);
    dfx_id(9, id_bytes);
    CHECK(t, resv_view(dfx_resv(), id_bytes, &view));
    CHECK_EQ_U64(t, view.core.party, 5);
    CHECK_EQ_I64(t, dfx_sync()->cursor.k_ms, ((int64_t)DFX_NOW + 30) * 1000);
    CHECK(t, dfx_quiet());
}

static void t_an_empty_site_still_completes_every_pull(ctest_t *t) {
    CHECK(t, dfx_open());
    CHECK(t, dfx_tick(DFX_NOW));
    CHECK_EQ_U64(t, dfx_calls(D1_OP_RESV_CHANGED), 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_EVENTS), 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_SERIES), 1);
    CHECK_EQ_U64(t, dfx_calls(D1_OP_RESV_MISSING), 0);
    CHECK_EQ_U64(t, dfx_sync()->run.stream[D1_STREAM_EVENTS].going, 0);
    CHECK_EQ_U64(t, dfx_sync()->run.outcome, CLUB_NET_OK);
    CHECK(t, !dfx_tick(DFX_NOW + 1));
    CHECK(t, dfx_quiet());
}

CTEST_SUITE("d1sync_start",
            {"the_first_call_reads_the_reservation_table_from_its_start",
             t_the_first_call_reads_the_reservation_table_from_its_start},
            {"a_cold_start_chains_every_pull_in_one_instant", t_a_cold_start_chains_every_pull_in_one_instant},
            {"the_full_first_pull_counts_as_the_hourly_reconcile",
             t_the_full_first_pull_counts_as_the_hourly_reconcile},
            {"steady_state_pulls_append_nothing", t_steady_state_pulls_append_nothing},
            {"an_outside_edit_reaches_the_mirror_within_a_minute",
             t_an_outside_edit_reaches_the_mirror_within_a_minute},
            {"an_empty_site_still_completes_every_pull", t_an_empty_site_still_completes_every_pull})
