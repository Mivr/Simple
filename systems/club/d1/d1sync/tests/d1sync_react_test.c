#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { NOW = DFX_NOW, FAR = DFX_NOW + 100000, EVENT_TAG = 200, CORR = 77, MONO = 123456 };

static ev_t g_events[DFX_EMIT_CAP];

static void quiet_state(void) {
    uint8_t stream;
    memset(&dfx_state, 0, sizeof dfx_state);
    for (stream = 0; stream < D1_STREAMS; stream++) dfx_state.run.stream[stream].due_utc = FAR;
    dfx_state.run.configured = 1;
    dfx_state.run.now_utc = NOW - 1;
}

static bool waiting_change(void) {
    return dfx_calendar_event(EVENT_TAG) && dfx_mirror(3, NOW - 900) && dfx_request_party(3, 4, NOW - 10);
}

static void t_a_tick_sends_new_counts_then_the_call(ctest_t *t) {
    static const uint16_t types[] = {D1_COUNTS, D1_STARTED, CLUB_NET_WANTED};
    d1_counts_t counts;
    ev_t tick = dfx_ev_tick(NOW);
    CHECK(t, dfx_open());
    CHECK(t, waiting_change());
    quiet_state();
    CHECK_EQ_U64(t, dfx_step(&tick), 3);
    CHECK(t, dfx_out_types(types, 3));
    memcpy(&counts, dfx_out.ev[0].p.b, sizeof counts);
    CHECK_EQ_U64(t, counts.waiting, 1);
    CHECK_EQ_U64(t, counts.failed, 0);
    CHECK_EQ_U64(t, dfx_state.counts.waiting, 1);
    tick = dfx_ev_tick(NOW + 1);
    CHECK_EQ_U64(t, dfx_react(&tick), 0);
}

static void t_started_and_wanted_describe_the_same_call(ctest_t *t) {
    d1_started_t started;
    club_net_wanted_t wanted;
    ev_t tick = dfx_ev_tick(NOW);
    tick.h.corr = CORR;
    tick.h.mono_ms = MONO;
    CHECK(t, dfx_open());
    CHECK_EQ_U64(t, dfx_react(&tick), 2);
    memcpy(&started, dfx_out.ev[0].p.b, sizeof started);
    memcpy(&wanted, dfx_out.ev[1].p.b, sizeof wanted);
    CHECK_EQ_U64(t, started.call, wanted.call);
    CHECK_EQ_U64(t, started.op, wanted.op);
    CHECK_EQ_I64(t, started.now_utc, NOW);
    CHECK_EQ_MEM(t, started.arg, sizeof started.arg, wanted.arg, sizeof wanted.arg);
    CHECK_EQ_U64(t, dfx_out.ev[0].h.corr, CORR);
    CHECK_EQ_U64(t, dfx_out.ev[1].h.corr, CORR);
    CHECK_EQ_U64(t, dfx_out.ev[0].h.mono_ms, MONO);
    CHECK_EQ_U64(t, dfx_out.ev[1].h.mono_ms, MONO);
}

static void t_sync_now_for_this_adapter_only_wakes(ctest_t *t) {
    static const uint16_t types[] = {D1_WAKE};
    ev_t mine = dfx_ev_sync_now(CLUB_ADAPTER_D1), other = dfx_ev_sync_now(CLUB_ADAPTER_ICASH);
    CHECK(t, dfx_open());
    CHECK_EQ_U64(t, dfx_react(&mine), 1);
    CHECK(t, dfx_out_types(types, 1));
    CHECK_EQ_U64(t, dfx_react(&other), 0);
    dfx_start(D1_OP_EVENTS, NULL, NOW);
    CHECK_EQ_U64(t, dfx_react(&mine), 1);
}

static void t_a_done_of_another_call_adapter_or_op_is_ignored(ctest_t *t) {
    ev_t done;
    CHECK(t, dfx_open());
    done = dfx_ev_done(1, D1_OP_EVENTS, CLUB_NET_OK, 200, NULL);
    CHECK_EQ_U64(t, dfx_react(&done), 0);
    dfx_start(D1_OP_EVENTS, NULL, NOW);
    done = dfx_ev_done(2, D1_OP_EVENTS, CLUB_NET_OK, 200, NULL);
    CHECK_EQ_U64(t, dfx_react(&done), 0);
    done = dfx_ev_done(1, D1_OP_SERIES, CLUB_NET_OK, 200, NULL);
    CHECK_EQ_U64(t, dfx_react(&done), 0);
    done = dfx_ev_done(1, D1_OP_EVENTS, CLUB_NET_OK, 200, NULL);
    done.p.b[6] = CLUB_ADAPTER_ICASH;
    CHECK_EQ_U64(t, dfx_react(&done), 0);
}

static void t_a_done_is_ended_with_the_last_signal_time(ctest_t *t) {
    club_net_done_t ended;
    d1_done_page_t page = dfx_page_done(D1_DONE_ROWS, 1, 4);
    ev_t done;
    CHECK(t, dfx_open());
    quiet_state();
    dfx_start(D1_OP_EVENTS, NULL, NOW);
    done = dfx_ev_done(1, D1_OP_EVENTS, CLUB_NET_OK, 200, &page);
    CHECK_EQ_U64(t, dfx_react(&done), 1);
    CHECK_EQ_U64(t, dfx_out.ev[0].h.type, D1_ENDED);
    memcpy(&ended, dfx_out.ev[0].p.b, sizeof ended);
    CHECK_EQ_I64(t, ended.now_utc, NOW);
    CHECK_EQ_U64(t, ended.call, 1);
    CHECK_EQ_MEM(t, ended.arg, sizeof page, &page, sizeof page);
}

static void t_three_event_pages_chain_without_a_tick(ctest_t *t) {
    static const uint16_t types[] = {D1_ENDED, D1_STARTED, CLUB_NET_WANTED};
    d1_done_page_t full = dfx_page_done(D1_DONE_ROWS, D1_EVENTS_PAGE, 4);
    d1_done_page_t last = dfx_page_done(D1_DONE_ROWS, 3, 8);
    d1_arg_page_t arg = dfx_page_arg(0, D1_PAGE_GAPS_OK);
    CHECK(t, dfx_open());
    quiet_state();
    dfx_start(D1_OP_EVENTS, &arg, NOW);
    CHECK_EQ_U64(t, dfx_finish(CLUB_NET_OK, 200, &full, NOW + 1), 3);
    CHECK(t, dfx_out_types(types, 3));
    CHECK_EQ_U64(t, dfx_finish(CLUB_NET_OK, 200, &full, NOW + 2), 3);
    CHECK(t, dfx_out_types(types, 3));
    memcpy(&arg, dfx_state.run.stream[D1_STREAM_EVENTS].next, sizeof arg);
    CHECK_EQ_U64(t, arg.page, 2);
    CHECK_EQ_U64(t, dfx_finish(CLUB_NET_OK, 200, &last, NOW + 3), 1);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_EVENTS].pages, 3);
    CHECK_EQ_U64(t, dfx_state.run.stream[D1_STREAM_EVENTS].going, 0);
    CHECK_EQ_U64(t, dfx_state.run.call, 0);
}

static void t_a_failed_pull_starts_again_at_page_zero_after_the_back_off(ctest_t *t) {
    d1_done_page_t full = dfx_page_done(D1_DONE_ROWS, D1_EVENTS_PAGE, 4);
    d1_arg_page_t arg = dfx_page_arg(0, D1_PAGE_GAPS_OK);
    club_net_wanted_t wanted;
    ev_t tick;
    CHECK(t, dfx_open());
    quiet_state();
    dfx_state.run.stream[D1_STREAM_EVENTS].due_utc = NOW;
    dfx_start(D1_OP_EVENTS, &arg, NOW);
    (void)dfx_finish(CLUB_NET_OK, 200, &full, NOW);
    CHECK_EQ_U64(t, dfx_finish(CLUB_NET_TIMEOUT, 0, NULL, NOW + 1), 1);
    tick = dfx_ev_tick(NOW + D1_RETRY_FIRST_S);
    CHECK_EQ_U64(t, dfx_react(&tick), 0);
    tick = dfx_ev_tick(NOW + 1 + D1_RETRY_FIRST_S);
    CHECK_EQ_U64(t, dfx_react(&tick), 2);
    memcpy(&wanted, dfx_out.ev[1].p.b, sizeof wanted);
    memcpy(&arg, wanted.arg, sizeof arg);
    CHECK_EQ_U64(t, wanted.op, D1_OP_EVENTS);
    CHECK_EQ_U64(t, arg.page, 0);
}

static void t_reactors_ignore_null_and_foreign_inputs(ctest_t *t) {
    const void *slices[4] = {&dfx_state, NULL, NULL, NULL};
    rx_emit_t out = {g_events, 0, DFX_EMIT_CAP};
    ev_t tick = dfx_ev_tick(NOW), wake = dfx_ev_signal(D1_WAKE, (const uint8_t[8]){0}, 8);
    memset(&dfx_state, 0, sizeof dfx_state);
    d1sync_tick_react(slices, &tick, &out);
    d1sync_tick_react(NULL, &tick, &out);
    d1sync_done_react(slices, &tick, &out);
    d1sync_tick_react(slices, NULL, &out);
    CHECK_EQ_U64(t, out.n, 0);
    CHECK(t, dfx_open());
    CHECK_EQ_U64(t, dfx_react(&wake), 0);
}

static void t_status_reports_every_field(ctest_t *t) {
    club_sync_status_t status;
    memset(&dfx_state, 0, sizeof dfx_state);
    dfx_state.run.last_ok_utc = NOW - 60;
    dfx_state.run.last_failure_utc = NOW - 30;
    dfx_state.run.outcome = CLUB_NET_TIMEOUT;
    dfx_state.counts.waiting = 2;
    dfx_state.counts.failed = 1;
    dfx_state.run.call = 4;
    dfx_state.run.stream[D1_STREAM_EVENTS].skipped_last = 3;
    dfx_state.run.stream[D1_STREAM_RESV_ALL].skipped_last = 65000;
    CHECK(t, d1sync_status(&dfx_state, &status));
    CHECK_EQ_I64(t, status.last_ok_utc, NOW - 60);
    CHECK_EQ_I64(t, status.last_failure_utc, NOW - 30);
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, status.waiting_changes, 2);
    CHECK_EQ_U64(t, status.failed_changes, 1);
    CHECK_EQ_U64(t, status.in_flight, 1);
    CHECK_EQ_U64(t, status.skipped_records, 65003);
    dfx_state.run.stream[D1_STREAM_SERIES].skipped_last = 1000;
    CHECK(t, d1sync_status(&dfx_state, &status));
    CHECK_EQ_U64(t, status.skipped_records, 65535);
    CHECK(t, !d1sync_status(NULL, &status));
    CHECK(t, !d1sync_status(&dfx_state, NULL));
    CHECK(t, d1_adapter.status == d1sync_status);
}

static void t_status_of_a_fresh_start_says_never(ctest_t *t) {
    club_sync_status_t status;
    memset(&dfx_state, 0, sizeof dfx_state);
    memset(&status, 0xAB, sizeof status);
    CHECK(t, d1sync_status(&dfx_state, &status));
    CHECK_EQ_I64(t, status.last_ok_utc, 0);
    CHECK_EQ_U64(t, status.in_flight, 0);
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, status.reserved[0], 0);
}

CTEST_SUITE("d1sync_react", {"a_tick_sends_new_counts_then_the_call", t_a_tick_sends_new_counts_then_the_call},
            {"started_and_wanted_describe_the_same_call", t_started_and_wanted_describe_the_same_call},
            {"sync_now_for_this_adapter_only_wakes", t_sync_now_for_this_adapter_only_wakes},
            {"a_done_of_another_call_adapter_or_op_is_ignored", t_a_done_of_another_call_adapter_or_op_is_ignored},
            {"a_done_is_ended_with_the_last_signal_time", t_a_done_is_ended_with_the_last_signal_time},
            {"three_event_pages_chain_without_a_tick", t_three_event_pages_chain_without_a_tick},
            {"a_failed_pull_starts_again_at_page_zero_after_the_back_off",
             t_a_failed_pull_starts_again_at_page_zero_after_the_back_off},
            {"reactors_ignore_null_and_foreign_inputs", t_reactors_ignore_null_and_foreign_inputs},
            {"status_reports_every_field", t_status_reports_every_field},
            {"status_of_a_fresh_start_says_never", t_status_of_a_fresh_start_says_never})
