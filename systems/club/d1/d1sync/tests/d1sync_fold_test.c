#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { NOW = DFX_NOW };

static d1sync_slice_t g_before;

static void fresh(void) {
    memset(&dfx_state, 0, sizeof dfx_state);
}

static void fold(uint16_t type, const void *payload, size_t bytes) {
    ev_t event = dfx_ev_signal(type, payload, bytes);
    d1sync_fold(&dfx_state, &event);
}

static void end_call(uint32_t call, uint16_t operation) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.op = operation;
    done.adapter = CLUB_ADAPTER_D1;
    done.outcome = CLUB_NET_OK;
    done.http_status = 200;
    done.now_utc = NOW + 3;
    done.arg[0] = D1_DONE_ROWS;
    fold(D1_ENDED, &done, sizeof done);
}

static bool unchanged(void) {
    return memcmp(&g_before, &dfx_state, sizeof g_before) == 0;
}

static void t_started_takes_the_call(ctest_t *t) {
    d1_arg_page_t arg = dfx_page_arg(0, D1_PAGE_GAPS_OK);
    fresh();
    dfx_state.run.stream[D1_STREAM_EVENTS].pages = 3;
    dfx_state.run.stream[D1_STREAM_EVENTS].skipped = 2;
    dfx_start(D1_OP_EVENTS, &arg, NOW);
    CHECK_EQ_U64(t, dfx_state.run.call, 1);
    CHECK_EQ_U64(t, dfx_state.run.last_call, 1);
    CHECK_EQ_U64(t, dfx_state.run.op, D1_OP_EVENTS);
    CHECK_EQ_I64(t, dfx_state.run.now_utc, NOW);
    CHECK_EQ_I64(t, dfx_state.run.since_utc, NOW);
    CHECK_EQ_I64(t, dfx_state.run.tat_utc, NOW + D1_CALL_COST_S);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_EVENTS].going, 1);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_EVENTS].pages, 0);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_EVENTS].skipped, 0);
    CHECK_EQ_MEM(t, dfx_state.run.stream[D1_STREAM_EVENTS].next, sizeof arg, &arg, sizeof arg);
}

static void t_started_of_a_later_page_keeps_the_counts(ctest_t *t) {
    d1_arg_page_t arg = dfx_page_arg(2, D1_PAGE_GAPS_OK);
    fresh();
    dfx_state.run.stream[D1_STREAM_RESV_ALL].pages = 2;
    dfx_state.run.stream[D1_STREAM_RESV_ALL].skipped = 4;
    dfx_start(D1_OP_RESV_ALL, &arg, NOW);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_ALL].pages, 2);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_ALL].skipped, 4);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_ALL].going, 1);
}

static void t_started_from_the_table_start_marks_a_whole_table_pull(ctest_t *t) {
    d1_arg_changed_t whole = dfx_changed_arg(0, 0), recent = dfx_changed_arg(5000, 0);
    fresh();
    dfx_start(D1_OP_RESV_CHANGED, &whole, NOW);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_CHANGED].going, 2);
    fresh();
    dfx_start(D1_OP_RESV_CHANGED, &recent, NOW);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_CHANGED].going, 1);
}

static void t_started_of_the_missing_check_starts_at_the_lowest_id(ctest_t *t) {
    d1_arg_missing_t arg;
    memset(&arg, 0, sizeof arg);
    arg.from_lowest = 1;
    arg.count = 3;
    fresh();
    dfx_state.run.stream[D1_STREAM_RESV_MISSING].pages = 7;
    dfx_start(D1_OP_RESV_MISSING, &arg, NOW);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_MISSING].pages, 0);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_MISSING].going, 1);
}

static void t_started_check_and_push_take_the_change(ctest_t *t) {
    d1_arg_change_t arg = dfx_change_arg(9, 2);
    fresh();
    dfx_start(D1_OP_CHECK, &arg, NOW);
    CHECK_EQ_U64(t, dfx_state.run.push.change, 9);
    CHECK_EQ_U64(t, dfx_state.run.push.rounds, 2);
    CHECK_EQ_U64(t, dfx_state.run.push.phase, D1_PHASE_CHECK);
    dfx_start(D1_OP_PUSH, &arg, NOW + 1);
    CHECK_EQ_U64(t, dfx_state.run.push.phase, D1_PHASE_PUSH);
    CHECK_EQ_I64(t, dfx_state.run.push.next_utc, NOW + 1);
}

static void t_the_bucket_advances_from_the_later_of_itself_and_now(ctest_t *t) {
    fresh();
    dfx_state.run.tat_utc = NOW + 50;
    dfx_start(D1_OP_SERIES, NULL, NOW);
    CHECK_EQ_I64(t, dfx_state.run.tat_utc, NOW + 50 + D1_CALL_COST_S);
    dfx_state.run.tat_utc = NOW - 500;
    dfx_start(D1_OP_SERIES, NULL, NOW);
    CHECK_EQ_I64(t, dfx_state.run.tat_utc, NOW + D1_CALL_COST_S);
}

static void t_ended_of_the_call_ends_it(ctest_t *t) {
    fresh();
    dfx_start(D1_OP_SERIES, NULL, NOW);
    end_call(1, D1_OP_SERIES);
    CHECK_EQ_U64(t, dfx_state.run.call, 0);
    CHECK_EQ_I64(t, dfx_state.run.now_utc, NOW + 3);
    CHECK_EQ_I64(t, dfx_state.run.last_ok_utc, NOW + 3);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_SERIES].going, 0);
}

static void t_ended_of_another_call_or_op_is_ignored(ctest_t *t) {
    fresh();
    dfx_start(D1_OP_SERIES, NULL, NOW);
    g_before = dfx_state;
    end_call(2, D1_OP_SERIES);
    CHECK(t, unchanged());
    end_call(1, D1_OP_EVENTS);
    CHECK(t, unchanged());
    end_call(1, D1_OP_SERIES);
    g_before = dfx_state;
    end_call(1, D1_OP_SERIES);
    CHECK(t, unchanged());
}

static void t_counts_are_copied_and_twice_is_once(ctest_t *t) {
    d1_counts_t counts = {4, 1};
    fresh();
    fold(D1_COUNTS, &counts, sizeof counts);
    CHECK_EQ_U64(t, dfx_state.counts.waiting, 4);
    CHECK_EQ_U64(t, dfx_state.counts.failed, 1);
    g_before = dfx_state;
    fold(D1_COUNTS, &counts, sizeof counts);
    CHECK(t, unchanged());
}

static void t_wake_makes_everything_due_and_twice_is_once(ctest_t *t) {
    d1_wake_t woken;
    uint8_t stream;
    memset(&woken, 0, sizeof woken);
    fresh();
    for (stream = 0; stream < D1_STREAMS; stream++) dfx_state.run.stream[stream].due_utc = NOW + 100;
    dfx_state.run.backoff_utc = NOW + 900;
    dfx_state.run.push.next_utc = NOW + 60;
    dfx_state.run.not_configured = 1;
    dfx_state.run.tat_utc = NOW + 100;
    fold(D1_WAKE, &woken, sizeof woken);
    for (stream = 0; stream < D1_STREAMS; stream++) CHECK_EQ_I64(t, dfx_state.run.stream[stream].due_utc, 0);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, 0);
    CHECK_EQ_I64(t, dfx_state.run.push.next_utc, 0);
    CHECK_EQ_U64(t, dfx_state.run.not_configured, 0);
    CHECK_EQ_I64(t, dfx_state.run.tat_utc, NOW + 100);
    g_before = dfx_state;
    fold(D1_WAKE, &woken, sizeof woken);
    CHECK(t, unchanged());
}

static void t_the_fold_ignores_null_and_foreign_events(ctest_t *t) {
    ev_t tick = dfx_ev_tick(NOW), bad = dfx_ev_tick(NOW);
    fresh();
    g_before = dfx_state;
    d1sync_fold(NULL, &tick);
    d1sync_fold(&dfx_state, NULL);
    d1sync_fold(&dfx_state, &tick);
    bad.h.type = D1_COUNTS;
    bad.h.ver = 9;
    d1sync_fold(&dfx_state, &bad);
    CHECK(t, unchanged());
}

CTEST_SUITE("d1sync_fold", {"started_takes_the_call", t_started_takes_the_call},
            {"started_of_a_later_page_keeps_the_counts", t_started_of_a_later_page_keeps_the_counts},
            {"started_from_the_table_start_marks_a_whole_table_pull",
             t_started_from_the_table_start_marks_a_whole_table_pull},
            {"started_of_the_missing_check_starts_at_the_lowest_id",
             t_started_of_the_missing_check_starts_at_the_lowest_id},
            {"started_check_and_push_take_the_change", t_started_check_and_push_take_the_change},
            {"the_bucket_advances_from_the_later_of_itself_and_now",
             t_the_bucket_advances_from_the_later_of_itself_and_now},
            {"ended_of_the_call_ends_it", t_ended_of_the_call_ends_it},
            {"ended_of_another_call_or_op_is_ignored", t_ended_of_another_call_or_op_is_ignored},
            {"counts_are_copied_and_twice_is_once", t_counts_are_copied_and_twice_is_once},
            {"wake_makes_everything_due_and_twice_is_once", t_wake_makes_everything_due_and_twice_is_once},
            {"the_fold_ignores_null_and_foreign_events", t_the_fold_ignores_null_and_foreign_events})
