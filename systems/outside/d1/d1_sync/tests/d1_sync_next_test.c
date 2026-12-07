#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { HEAD_TAG = 3, HEAD_PARTY = 4, STEADY_TICKS = 60 };

static d1_sync_sync image;

static d1_sync_sync *edit(void) {
    image = *d1_sync_bench_sync();
    return &image;
}

static bool apply(void) {
    return d1_sync_bench_preset(&image);
}

static bool waiting_change(void) {
    return d1_sync_bench_event(BENCH_EVENT_TAG) && d1_sync_bench_mirror(HEAD_TAG, BENCH_NOW - 900, BENCH_PARTY) &&
           bench_request_party(HEAD_TAG, 1, HEAD_PARTY);
}

static uint32_t head_change(void) {
    outside_venue_outbound change;
    if (!outside_venue_next_outbound(bench_venue(), &change)) return 0;
    return change.request.change;
}

static outcall_want asked(void) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    if (!d1_sync_bench_output(D1_OUTCALL_WANT, &want, sizeof want)) want.operation = 0;
    return want;
}

static void going(uint8_t stream, uint16_t page) {
    d1_arg_page arg = bench_page_arg(page, D1_PAGE_GAPS_OK);
    image.stream[stream].going = D1_SYNC_GOING_PAGES;
    memcpy(image.stream[stream].next, &arg, sizeof arg);
}

static void t_the_first_call_after_a_start_reads_from_the_table_start(ctest_t *test) {
    d1_arg_changed arg;
    d1_started started;
    outcall_want want;
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_I64(test, d1_sync_bench_tick_deliver(0), EVTEST_OK);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 2);
    started = d1_sync_bench_chosen();
    want = asked();
    memcpy(&arg, started.arg, sizeof arg);
    CHECK_EQ_U64(test, started.operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_I64(test, arg.from_ms, 0);
    CHECK_EQ_U64(test, arg.page, 0);
    CHECK_EQ_U64(test, started.call, 1);
    CHECK_EQ_U64(test, want.call, 1);
    CHECK_EQ_U64(test, want.service, D1_SYNC_SERVICE);
    CHECK_EQ_U64(test, want.operation, D1_OP_RESV_CHANGED);
    CHECK_EQ_U64(test, want.budget_ms, D1_SYNC_BUDGET_READ_MS);
    CHECK_EQ_U64(test, want.attempts_max, D1_SYNC_ATTEMPTS);
    CHECK(test, memcmp(want.arg, started.arg, sizeof started.arg) == 0);
}

static void t_no_call_before_the_clock_is_known(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    d1_sync_bench_at(0);
    CHECK_EQ_U64(test, bench_next_operation(), 0);
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
}

static void t_no_call_while_not_configured_backing_off_or_out_of_calls(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    edit()->not_configured = 1;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), 0);
    CHECK(test, d1_sync_bench_reset());
    edit()->left_s[D1_SYNC_COUNT_RETRY] = 2;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), 0);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_RESV_CHANGED);
    CHECK(test, d1_sync_bench_reset());
    edit()->left_s[D1_SYNC_COUNT_HOLD] = (D1_SYNC_BURST_CALLS - 1) * D1_SYNC_CALL_COST_S + 2;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), 0);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_RESV_CHANGED);
}

static void t_a_call_in_flight_is_given_up_after_two_minutes(ctest_t *test) {
    d1_ended ended;
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_SERIES, NULL));
    for (uint32_t tick = 0; tick < D1_SYNC_GIVE_UP_S; tick++) {
        CHECK(test, d1_sync_bench_tick(0));
        CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    }
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 1);
    CHECK(test, d1_sync_bench_output(D1_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.call, 1);
    CHECK_EQ_U64(test, ended.operation, D1_OP_SERIES);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, d1_sync_bench_sync()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, d1_sync_bench_sync()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_FIRST_S);
}

static uint32_t calls_in(uint32_t ticks) {
    d1_done_page done = bench_page_done(D1_DONE_ROWS, D1_SYNC_RESV_PAGE, 1);
    uint32_t calls = 0;
    for (uint32_t tick = 0; tick < ticks; tick++) {
        if (!d1_sync_bench_tick(0) || d1_sync_bench_outputs() == 0) continue;
        calls++;
        if (!bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &done)) return 0;
    }
    return calls;
}

static void t_the_bucket_allows_twenty_calls_then_one_every_six_seconds(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_quiet());
    edit();
    going(D1_SYNC_STREAM_RESV_ALL, 1);
    CHECK(test, apply());
    CHECK_EQ_U64(test, calls_in(D1_SYNC_BURST_CALLS), D1_SYNC_BURST_CALLS);
    (void)calls_in(D1_SYNC_BURST_CALLS);
    CHECK_EQ_U64(test, calls_in(STEADY_TICKS), STEADY_TICKS / D1_SYNC_CALL_COST_S);
    CHECK_EQ_U64(test, d1_sync_bench_sync()->stream[D1_SYNC_STREAM_RESV_ALL].going, D1_SYNC_GOING_PAGES);
}

static void t_a_waiting_change_comes_first(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && waiting_change() && d1_sync_bench_quiet());
    edit();
    going(D1_SYNC_STREAM_EVENTS, 1);
    image.left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_CHANGED] = 0;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_CHECK);
    edit()->configured = 0;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_EVENTS);
    edit()->stream[D1_SYNC_STREAM_EVENTS].going = D1_SYNC_GOING_NO;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_RESV_CHANGED);
}

static void t_a_write_not_yet_due_lets_the_pulls_run(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && waiting_change() && d1_sync_bench_quiet());
    edit()->push_change = head_change();
    image.push_phase = D1_SYNC_PHASE_PUSH;
    image.left_s[D1_SYNC_COUNT_PUSH] = D1_SYNC_RETRY_FIRST_S + 1;
    image.left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_SERIES] = 0;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_SERIES);
    edit()->left_s[D1_SYNC_COUNT_PUSH] = 1;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_PUSH);
    CHECK_EQ_U64(test, asked().operation, D1_OP_PUSH);
}

static void t_a_new_head_change_starts_with_a_check(ctest_t *test) {
    d1_arg_change arg;
    CHECK(test, d1_sync_bench_reset() && waiting_change() && d1_sync_bench_quiet());
    edit()->push_change = 999;
    image.push_rounds = 4;
    image.push_phase = D1_SYNC_PHASE_PUSH;
    image.left_s[D1_SYNC_COUNT_PUSH] = 500;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_CHECK);
    memcpy(&arg, d1_sync_bench_chosen().arg, sizeof arg);
    CHECK_EQ_U64(test, arg.rounds, 0);
    CHECK_EQ_U64(test, arg.kind, RESERVATIONS_KIND_UPDATE);
    CHECK_EQ_U64(test, arg.fields, RESERVATIONS_CHANGE_PARTY);
    CHECK_EQ_U64(test, arg.party, HEAD_PARTY);
    CHECK_EQ_U64(test, arg.change, head_change());
    CHECK(test, arg.change != 0 && arg.change != 999);
}

static void t_a_write_has_the_longer_budget(ctest_t *test) {
    d1_arg_change arg;
    CHECK(test, d1_sync_bench_reset() && waiting_change() && d1_sync_bench_quiet());
    edit()->push_change = head_change();
    image.push_phase = D1_SYNC_PHASE_PUSH;
    image.push_rounds = 1;
    image.call = UINT32_MAX;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_PUSH);
    CHECK_EQ_U64(test, asked().budget_ms, D1_SYNC_BUDGET_WRITE_MS);
    CHECK_EQ_U64(test, asked().call, 1);
    memcpy(&arg, d1_sync_bench_chosen().arg, sizeof arg);
    CHECK_EQ_U64(test, arg.rounds, 1);
}

static void t_pulls_in_progress_come_in_priority_order(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_quiet());
    edit();
    going(D1_SYNC_STREAM_RESV_ALL, 1);
    going(D1_SYNC_STREAM_SERIES, 1);
    image.left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_CHANGED] = 0;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_SERIES);
    edit()->stream[D1_SYNC_STREAM_SERIES].going = D1_SYNC_GOING_NO;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), D1_OP_RESV_ALL);
}

static void t_due_pulls_come_in_priority_order(ctest_t *test) {
    static const uint16_t order[] = {D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES, D1_OP_RESV_ALL};
    CHECK(test, d1_sync_bench_reset());
    for (uint8_t stream = 0; stream < 4; stream++) {
        CHECK_EQ_U64(test, bench_next_operation(), order[stream]);
        edit()->left_s[D1_SYNC_COUNT_DUE + stream] = BENCH_FAR;
        CHECK(test, apply());
    }
    CHECK_EQ_U64(test, bench_next_operation(), 0);
}

static int64_t from_ms_at(int64_t cursor_ms) {
    d1_arg_changed arg;
    edit()->cursor_ms = cursor_ms;
    if (!apply() || bench_next_operation() != D1_OP_RESV_CHANGED) return -1;
    memcpy(&arg, d1_sync_bench_chosen().arg, sizeof arg);
    return arg.from_ms;
}

static void t_the_change_pull_starts_two_minutes_before_the_cursor(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_I64(test, from_ms_at(5000000), 5000000 - D1_SYNC_OVERLAP_MS);
    CHECK_EQ_I64(test, from_ms_at(D1_SYNC_OVERLAP_MS), 0);
    CHECK_EQ_I64(test, from_ms_at(INT64_MAX), INT64_MAX - D1_SYNC_OVERLAP_MS);
}

static uint8_t flags_of(uint8_t stream) {
    static const uint16_t operations[] = {D1_OP_RESV_CHANGED, D1_OP_EVENTS, D1_OP_SERIES, D1_OP_RESV_ALL};
    d1_arg_page arg;
    if (!d1_sync_bench_quiet()) return UINT8_MAX;
    edit()->left_s[D1_SYNC_COUNT_DUE + stream] = 0;
    if (!apply() || bench_next_operation() != operations[stream]) return UINT8_MAX;
    memcpy(&arg, d1_sync_bench_chosen().arg, sizeof arg);
    return arg.flags;
}

static void t_an_empty_calendar_lets_an_empty_listing_sweep(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_U64(test, flags_of(D1_SYNC_STREAM_EVENTS), D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK);
    CHECK_EQ_U64(test, flags_of(D1_SYNC_STREAM_SERIES), D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK);
    CHECK_EQ_U64(test, flags_of(D1_SYNC_STREAM_RESV_ALL), D1_PAGE_GAPS_OK);
    CHECK(test, d1_sync_bench_event(BENCH_EVENT_TAG) && d1_sync_bench_series(BENCH_SERIES_TAG));
    CHECK_EQ_U64(test, flags_of(D1_SYNC_STREAM_EVENTS), D1_PAGE_GAPS_OK);
    CHECK_EQ_U64(test, flags_of(D1_SYNC_STREAM_SERIES), D1_PAGE_GAPS_OK);
}

static d1_arg_missing missing_asked(void) {
    d1_arg_missing arg;
    memset(&arg, 0, sizeof arg);
    if (bench_next_operation() == D1_OP_RESV_MISSING) memcpy(&arg, d1_sync_bench_chosen().arg, sizeof arg);
    return arg;
}

static void t_the_missing_check_names_the_mirror_ids_in_range(ctest_t *test) {
    d1_arg_missing arg;
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_quiet());
    edit()->left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_MISSING] = 0;
    CHECK(test, apply());
    CHECK_EQ_U64(test, bench_next_operation(), 0);
    CHECK(test, d1_sync_bench_mirror(2, BENCH_NOW - 50, 2) && d1_sync_bench_mirror(5, BENCH_NOW - 50, 2));
    CHECK(test, d1_sync_bench_mirror(9, BENCH_NOW - 50, 2));
    arg = missing_asked();
    d1_sync_bench_id(9, last);
    CHECK_EQ_U64(test, arg.from_lowest, 1);
    CHECK_EQ_U64(test, arg.count, 3);
    CHECK(test, memcmp(arg.upto, last, sizeof last) == 0);
    memset(&arg, 0, sizeof arg);
    d1_sync_bench_id(2, arg.after);
    edit()->stream[D1_SYNC_STREAM_RESV_MISSING].going = D1_SYNC_GOING_PAGES;
    memcpy(image.stream[D1_SYNC_STREAM_RESV_MISSING].next, &arg, sizeof arg);
    CHECK(test, apply());
    arg = missing_asked();
    CHECK_EQ_U64(test, arg.count, 2);
    CHECK_EQ_U64(test, arg.from_lowest, 0);
}

static void t_the_missing_check_names_at_most_a_page_of_ids(ctest_t *test) {
    d1_arg_missing arg;
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_quiet());
    for (uint32_t tag = 1; tag <= D1_SYNC_MISSING_PAGE + 3u; tag++) {
        CHECK(test, d1_sync_bench_mirror((uint8_t)tag, BENCH_NOW - 50, 2));
    }
    edit()->left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_MISSING] = 0;
    CHECK(test, apply());
    arg = missing_asked();
    d1_sync_bench_id(D1_SYNC_MISSING_PAGE, last);
    CHECK_EQ_U64(test, arg.count, D1_SYNC_MISSING_PAGE);
    CHECK(test, memcmp(arg.upto, last, sizeof last) == 0);
}

CTEST_SUITE("d1_sync_next",
            {"the_first_call_after_a_start_reads_from_the_table_start",
             t_the_first_call_after_a_start_reads_from_the_table_start},
            {"no_call_before_the_clock_is_known", t_no_call_before_the_clock_is_known},
            {"no_call_while_not_configured_backing_off_or_out_of_calls",
             t_no_call_while_not_configured_backing_off_or_out_of_calls},
            {"a_call_in_flight_is_given_up_after_two_minutes", t_a_call_in_flight_is_given_up_after_two_minutes},
            {"the_bucket_allows_twenty_calls_then_one_every_six_seconds",
             t_the_bucket_allows_twenty_calls_then_one_every_six_seconds},
            {"a_waiting_change_comes_first", t_a_waiting_change_comes_first},
            {"a_write_not_yet_due_lets_the_pulls_run", t_a_write_not_yet_due_lets_the_pulls_run},
            {"a_new_head_change_starts_with_a_check", t_a_new_head_change_starts_with_a_check},
            {"a_write_has_the_longer_budget", t_a_write_has_the_longer_budget},
            {"pulls_in_progress_come_in_priority_order", t_pulls_in_progress_come_in_priority_order},
            {"due_pulls_come_in_priority_order", t_due_pulls_come_in_priority_order},
            {"the_change_pull_starts_two_minutes_before_the_cursor",
             t_the_change_pull_starts_two_minutes_before_the_cursor},
            {"an_empty_calendar_lets_an_empty_listing_sweep", t_an_empty_calendar_lets_an_empty_listing_sweep},
            {"the_missing_check_names_the_mirror_ids_in_range", t_the_missing_check_names_the_mirror_ids_in_range},
            {"the_missing_check_names_at_most_a_page_of_ids", t_the_missing_check_names_at_most_a_page_of_ids})
