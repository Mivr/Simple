#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { NOW = DFX_NOW, FAR = DFX_NOW + 100000, EVENT_TAG = 200 };

static void quiet_state(void) {
    uint8_t stream;
    memset(&dfx_state, 0, sizeof dfx_state);
    for (stream = 0; stream < D1_STREAMS; stream++) dfx_state.run.stream[stream].due_utc = FAR;
    dfx_state.run.configured = 1;
    dfx_state.run.now_utc = NOW - 1;
}

static bool wanted(club_net_wanted_t *out) {
    const ev_t *event = dfx_find_out(CLUB_NET_WANTED);
    if (event == NULL) return false;
    memcpy(out, event->p.b, sizeof *out);
    return true;
}

static uint16_t next_op(int64_t now_utc) {
    club_net_wanted_t call;
    ev_t tick = dfx_ev_tick(now_utc);
    (void)dfx_react(&tick);
    return wanted(&call) ? call.op : 0;
}

static bool waiting_change(void) {
    return dfx_calendar_event(EVENT_TAG) && dfx_mirror(3, NOW - 900) && dfx_request_party(3, 4, NOW - 10);
}

static void t_the_first_call_after_a_start_reads_from_the_table_start(ctest_t *t) {
    club_net_wanted_t call;
    d1_arg_changed_t arg;
    ev_t tick = dfx_ev_tick(NOW);
    CHECK(t, dfx_open());
    CHECK_EQ_U64(t, dfx_react(&tick), 2);
    CHECK(t, wanted(&call));
    memcpy(&arg, call.arg, sizeof arg);
    CHECK_EQ_U64(t, call.op, D1_OP_RESV_CHANGED);
    CHECK_EQ_I64(t, arg.from_ms, 0);
    CHECK_EQ_U64(t, arg.page, 0);
    CHECK_EQ_U64(t, call.call, 1);
    CHECK_EQ_U64(t, call.adapter, CLUB_ADAPTER_D1);
    CHECK_EQ_U64(t, call.deadline_ms, D1_DEADLINE_READ_MS);
}

static void t_no_call_before_the_clock_is_known(ctest_t *t) {
    CHECK(t, dfx_open());
    CHECK_EQ_U64(t, next_op(0), 0);
}

static void t_no_call_while_not_configured_backing_off_or_out_of_calls(ctest_t *t) {
    CHECK(t, dfx_open());
    dfx_state.run.not_configured = 1;
    CHECK_EQ_U64(t, next_op(NOW), 0);
    memset(&dfx_state, 0, sizeof dfx_state);
    dfx_state.run.backoff_utc = NOW + 1;
    CHECK_EQ_U64(t, next_op(NOW), 0);
    CHECK_EQ_U64(t, next_op(NOW + 1), D1_OP_RESV_CHANGED);
    memset(&dfx_state, 0, sizeof dfx_state);
    dfx_state.run.tat_utc = NOW + 115;
    CHECK_EQ_U64(t, next_op(NOW), 0);
    CHECK_EQ_U64(t, next_op(NOW + 1), D1_OP_RESV_CHANGED);
}

static void t_a_call_in_flight_blocks_until_it_is_two_minutes_old(ctest_t *t) {
    club_net_wanted_t call;
    CHECK(t, dfx_open());
    dfx_start(D1_OP_SERIES, NULL, NOW);
    CHECK_EQ_U64(t, next_op(NOW + D1_STALE_S - 1), 0);
    CHECK_EQ_U64(t, next_op(NOW + D1_STALE_S), D1_OP_SERIES);
    CHECK(t, wanted(&call));
    CHECK_EQ_U64(t, call.call, 2);
}

static int chained_calls(int64_t now_utc) {
    d1_done_page_t done = dfx_page_done(D1_DONE_ROWS, D1_RESV_PAGE, 1);
    ev_t tick = dfx_ev_tick(now_utc);
    int calls;
    if (dfx_step(&tick) == 0) return 0;
    for (calls = 1; calls < 40; calls++) {
        (void)dfx_finish(CLUB_NET_OK, 200, &done, now_utc);
        if (dfx_find_out(D1_STARTED) == NULL) break;
    }
    return calls;
}

static void t_the_bucket_allows_twenty_calls_then_one_every_six_seconds(ctest_t *t) {
    d1_arg_page_t arg = dfx_page_arg(1, D1_PAGE_GAPS_OK);
    CHECK(t, dfx_open());
    quiet_state();
    dfx_start(D1_OP_RESV_ALL, &arg, NOW - 1000);
    dfx_state.run.call = 0;
    dfx_state.run.tat_utc = 0;
    CHECK_EQ_I64(t, chained_calls(NOW), D1_BURST_CALLS);
    CHECK_EQ_I64(t, chained_calls(NOW + D1_CALL_COST_S - 1), 0);
    CHECK_EQ_I64(t, chained_calls(NOW + D1_CALL_COST_S), 1);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_RESV_ALL].going, 1);
    CHECK_EQ_U64(t, dfx_state.run.call, 0);
}

static void t_a_waiting_change_comes_first(ctest_t *t) {
    d1_arg_page_t arg = dfx_page_arg(1, D1_PAGE_GAPS_OK);
    CHECK(t, dfx_open());
    CHECK(t, waiting_change());
    quiet_state();
    dfx_start(D1_OP_EVENTS, &arg, NOW - 500);
    dfx_state.run.call = 0;
    dfx_state.run.stream[D1_STREAM_RESV_CHANGED].due_utc = NOW - 1;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_CHECK);
    dfx_state.run.configured = 0;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_EVENTS);
    dfx_state.run.stream[D1_STREAM_EVENTS].going = 0;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_RESV_CHANGED);
}

static void t_a_write_not_yet_due_lets_the_pulls_run(ctest_t *t) {
    resv_outbound_t change;
    CHECK(t, dfx_open());
    CHECK(t, waiting_change());
    CHECK(t, resv_next_change(dfx_resv(), dfx_texts(), &change));
    quiet_state();
    dfx_state.run.push.change = change.request.change;
    dfx_state.run.push.phase = D1_PHASE_PUSH;
    dfx_state.run.push.next_utc = NOW + 60;
    dfx_state.run.stream[D1_STREAM_SERIES].due_utc = NOW;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_SERIES);
    CHECK_EQ_U64(t, next_op(NOW + 60), D1_OP_PUSH);
    CHECK_EQ_U64(t, dfx_find_out(CLUB_NET_WANTED) != NULL, 1);
}

static void t_a_new_head_change_starts_with_a_check(ctest_t *t) {
    club_net_wanted_t call;
    d1_arg_change_t arg;
    CHECK(t, dfx_open());
    CHECK(t, waiting_change());
    quiet_state();
    dfx_state.run.push.change = 999;
    dfx_state.run.push.rounds = 4;
    dfx_state.run.push.phase = D1_PHASE_PUSH;
    dfx_state.run.push.next_utc = NOW + 500;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_CHECK);
    CHECK(t, wanted(&call));
    memcpy(&arg, call.arg, sizeof arg);
    CHECK_EQ_U64(t, arg.rounds, 0);
    CHECK_EQ_U64(t, arg.kind, RESV_UPDATE);
    CHECK_EQ_U64(t, arg.fields, RESV_F_PARTY);
    CHECK_EQ_U64(t, arg.party, 4);
    CHECK(t, arg.change != 0 && arg.change != 999);
}

static void t_a_write_has_the_longer_deadline(ctest_t *t) {
    club_net_wanted_t call;
    resv_outbound_t change;
    CHECK(t, dfx_open());
    CHECK(t, waiting_change());
    CHECK(t, resv_next_change(dfx_resv(), dfx_texts(), &change));
    quiet_state();
    dfx_state.run.push.change = change.request.change;
    dfx_state.run.push.phase = D1_PHASE_PUSH;
    dfx_state.run.push.rounds = 1;
    dfx_state.run.last_call = UINT32_MAX;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_PUSH);
    CHECK(t, wanted(&call));
    CHECK_EQ_U64(t, call.deadline_ms, D1_DEADLINE_WRITE_MS);
    CHECK_EQ_U64(t, call.call, 1);
}

static void t_pulls_in_progress_come_in_priority_order(ctest_t *t) {
    d1_arg_page_t arg = dfx_page_arg(1, D1_PAGE_GAPS_OK);
    CHECK(t, dfx_open());
    quiet_state();
    dfx_start(D1_OP_RESV_ALL, &arg, NOW - 500);
    dfx_start(D1_OP_SERIES, &arg, NOW - 500);
    dfx_state.run.call = 0;
    dfx_state.run.stream[D1_STREAM_RESV_CHANGED].due_utc = NOW - 1;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_SERIES);
    dfx_state.run.stream[D1_STREAM_SERIES].going = 0;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_RESV_ALL);
}

static void t_due_pulls_come_in_priority_order(ctest_t *t) {
    static const uint16_t order[] = {D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES, D1_OP_RESV_ALL};
    uint8_t stream;
    CHECK(t, dfx_open());
    memset(&dfx_state, 0, sizeof dfx_state);
    for (stream = 0; stream < 4; stream++) {
        CHECK_EQ_U64(t, next_op(NOW), order[stream]);
        dfx_state.run.stream[stream].due_utc = FAR;
    }
    CHECK_EQ_U64(t, next_op(NOW), 0);
}

static void t_the_change_pull_starts_two_minutes_before_the_cursor(ctest_t *t) {
    club_net_wanted_t call;
    d1_arg_changed_t arg;
    CHECK(t, dfx_open());
    dfx_state.cursor.k_ms = 5000000;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_RESV_CHANGED);
    CHECK(t, wanted(&call));
    memcpy(&arg, call.arg, sizeof arg);
    CHECK_EQ_I64(t, arg.from_ms, 5000000 - D1_OVERLAP_MS);
    dfx_state.cursor.k_ms = D1_OVERLAP_MS;
    (void)next_op(NOW);
    CHECK(t, wanted(&call));
    memcpy(&arg, call.arg, sizeof arg);
    CHECK_EQ_I64(t, arg.from_ms, 0);
}

static uint8_t flags_of(uint16_t operation) {
    club_net_wanted_t call;
    d1_arg_page_t arg;
    if (next_op(NOW) != operation || !wanted(&call)) return 0xFF;
    memcpy(&arg, call.arg, sizeof arg);
    return arg.flags;
}

static void t_an_empty_calendar_lets_an_empty_listing_sweep(ctest_t *t) {
    CHECK(t, dfx_open());
    quiet_state();
    dfx_state.run.stream[D1_STREAM_EVENTS].due_utc = NOW;
    CHECK_EQ_U64(t, flags_of(D1_OP_EVENTS), D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK);
    CHECK(t, dfx_calendar_event(EVENT_TAG));
    CHECK_EQ_U64(t, flags_of(D1_OP_EVENTS), D1_PAGE_GAPS_OK);
    quiet_state();
    dfx_state.run.stream[D1_STREAM_SERIES].due_utc = NOW;
    CHECK_EQ_U64(t, flags_of(D1_OP_SERIES), D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK);
    quiet_state();
    dfx_state.run.stream[D1_STREAM_RESV_ALL].due_utc = NOW;
    CHECK_EQ_U64(t, flags_of(D1_OP_RESV_ALL), D1_PAGE_GAPS_OK);
}

static void t_the_missing_check_names_the_mirror_ids_in_range(ctest_t *t) {
    club_net_wanted_t call;
    d1_arg_missing_t arg;
    uint8_t last[16];
    CHECK(t, dfx_open());
    quiet_state();
    dfx_state.run.stream[D1_STREAM_RESV_MISSING].due_utc = NOW;
    CHECK_EQ_U64(t, next_op(NOW), 0);
    CHECK(t, dfx_mirror(2, NOW - 50) && dfx_mirror(5, NOW - 50) && dfx_mirror(9, NOW - 50));
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_RESV_MISSING);
    CHECK(t, wanted(&call));
    memcpy(&arg, call.arg, sizeof arg);
    dfx_id(9, last);
    CHECK_EQ_U64(t, arg.from_lowest, 1);
    CHECK_EQ_U64(t, arg.count, 3);
    CHECK_EQ_MEM(t, arg.upto, 16, last, 16);
    memset(&arg, 0, sizeof arg);
    dfx_id(2, arg.after);
    dfx_start(D1_OP_RESV_MISSING, &arg, NOW - 500);
    dfx_state.run.call = 0;
    CHECK_EQ_U64(t, next_op(NOW), D1_OP_RESV_MISSING);
    CHECK(t, wanted(&call));
    memcpy(&arg, call.arg, sizeof arg);
    CHECK_EQ_U64(t, arg.count, 2);
    CHECK_EQ_U64(t, arg.from_lowest, 0);
}

CTEST_SUITE("d1sync_next",
            {"the_first_call_after_a_start_reads_from_the_table_start",
             t_the_first_call_after_a_start_reads_from_the_table_start},
            {"no_call_before_the_clock_is_known", t_no_call_before_the_clock_is_known},
            {"no_call_while_not_configured_backing_off_or_out_of_calls",
             t_no_call_while_not_configured_backing_off_or_out_of_calls},
            {"a_call_in_flight_blocks_until_it_is_two_minutes_old",
             t_a_call_in_flight_blocks_until_it_is_two_minutes_old},
            {"the_bucket_allows_twenty_calls_then_one_every_six_seconds",
             t_the_bucket_allows_twenty_calls_then_one_every_six_seconds},
            {"a_waiting_change_comes_first", t_a_waiting_change_comes_first},
            {"a_write_not_yet_due_lets_the_pulls_run", t_a_write_not_yet_due_lets_the_pulls_run},
            {"a_new_head_change_starts_with_a_check", t_a_new_head_change_starts_with_a_check},
            {"a_write_has_the_longer_deadline", t_a_write_has_the_longer_deadline},
            {"pulls_in_progress_come_in_priority_order", t_pulls_in_progress_come_in_priority_order},
            {"due_pulls_come_in_priority_order", t_due_pulls_come_in_priority_order},
            {"the_change_pull_starts_two_minutes_before_the_cursor",
             t_the_change_pull_starts_two_minutes_before_the_cursor},
            {"an_empty_calendar_lets_an_empty_listing_sweep", t_an_empty_calendar_lets_an_empty_listing_sweep},
            {"the_missing_check_names_the_mirror_ids_in_range", t_the_missing_check_names_the_mirror_ids_in_range})
