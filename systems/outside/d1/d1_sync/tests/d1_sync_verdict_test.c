#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { LAST_TAG = 9, UPTO_TAG = 77, FAR_DUE = 5000 };

static d1_sync_sync image;

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static const d1_sync_stream *stream(uint8_t which) {
    return &state()->stream[which];
}

static uint32_t due(uint8_t which) {
    return state()->left_s[D1_SYNC_COUNT_DUE + which];
}

static bool ended_ok(const void *done) {
    return bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, done);
}

static bool page_rows(uint16_t operation, uint16_t page, uint16_t rows, uint16_t skipped) {
    d1_arg_page arg = bench_page_arg(page, D1_PAGE_GAPS_OK);
    d1_done_page done = bench_page_done(D1_DONE_ROWS, rows, LAST_TAG);
    done.skipped = skipped;
    return bench_open_call(operation, &arg) && ended_ok(&done);
}

static bool with_due(uint8_t which, uint32_t seconds) {
    image = *state();
    image.left_s[D1_SYNC_COUNT_DUE + which] = seconds;
    return d1_sync_bench_preset(&image);
}

static void t_a_full_page_asks_for_the_next_page(ctest_t *test) {
    d1_arg_page next;
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_sync_bench_reset() && page_rows(D1_OP_EVENTS, 0, D1_SYNC_EVENTS_PAGE, 2));
    memcpy(&next, stream(D1_SYNC_STREAM_EVENTS)->next, sizeof next);
    d1_sync_bench_id(LAST_TAG, last);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->going, D1_SYNC_GOING_PAGES);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->pages, 1);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->skipped, 2);
    CHECK_EQ_U64(test, next.page, 1);
    CHECK_EQ_U64(test, next.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
    CHECK(test, memcmp(next.after_row, last, sizeof last) == 0);
    CHECK(test, memcmp(next.after_issued, last, sizeof last) == 0);
}

static void t_a_short_page_completes_the_pull(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && page_rows(D1_OP_SERIES, 0, D1_SYNC_SERIES_PAGE, 1));
    CHECK(test, page_rows(D1_OP_SERIES, 1, 7, 3));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_SERIES)->going, D1_SYNC_GOING_NO);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_SERIES), D1_SYNC_CALENDAR_PERIOD_S);
    CHECK_EQ_U64(test, state()->fresh & (1u << (D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_SERIES)),
                 1u << (D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_SERIES));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_SERIES)->skipped_last, 4);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_SERIES)->pages, 2);
}

static bool completes_after(uint16_t operation, uint8_t which, uint16_t limit, uint16_t pages_max) {
    uint16_t page;
    if (!d1_sync_bench_reset()) return false;
    for (page = 0; page + 1u < pages_max; page++) {
        if (!page_rows(operation, page, limit, 0) || stream(which)->going == D1_SYNC_GOING_NO) return false;
    }
    if (!page_rows(operation, page, limit, 0)) return false;
    return stream(which)->going == D1_SYNC_GOING_NO && stream(which)->pages == pages_max;
}

static void t_a_pull_stops_at_its_page_limit(ctest_t *test) {
    CHECK(test, completes_after(D1_OP_EVENTS, D1_SYNC_STREAM_EVENTS, D1_SYNC_EVENTS_PAGE, D1_SYNC_EVENTS_PAGES_MAX));
    CHECK(test, completes_after(D1_OP_SERIES, D1_SYNC_STREAM_SERIES, D1_SYNC_SERIES_PAGE, D1_SYNC_SERIES_PAGES_MAX));
    CHECK(test, completes_after(D1_OP_RESV_ALL, D1_SYNC_STREAM_RESV_ALL, D1_SYNC_RESV_PAGE, D1_SYNC_RESV_PAGES_MAX));
}

static void t_an_empty_listing_refused_completes_the_pull(ctest_t *test) {
    d1_arg_page arg = bench_page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page done = bench_page_done(D1_DONE_EMPTY_REFUSED, 0, 1);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_EVENTS, &arg) && ended_ok(&done));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_EVENTS)->going, D1_SYNC_GOING_NO);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_EVENTS), D1_SYNC_CALENDAR_PERIOD_S);
    CHECK_EQ_U64(test, state()->streak, 0);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], 0);
}

static void t_no_verdict_is_a_failure(ctest_t *test) {
    d1_arg_page arg = bench_page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page done = bench_page_done(D1_DONE_NONE, 0, 1);
    d1_arg_change change_arg = bench_change_arg(BENCH_CHANGE, 0);
    d1_done_change change = bench_change_done(D1_DONE_NONE, BENCH_CHANGE);
    CHECK(test, d1_sync_bench_reset() && bench_open_call(D1_OP_RESV_ALL, &arg) && ended_ok(&done));
    CHECK_EQ_U64(test, state()->streak, 1);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_FIRST_S);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_ALL)->going, D1_SYNC_GOING_NO);
    CHECK(test, bench_open_call(D1_OP_PUSH, &change_arg) && ended_ok(&change));
    CHECK_EQ_U64(test, state()->streak, 1);
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->push_change, BENCH_CHANGE);
}

static bool changed_rows(int64_t from_ms, uint16_t page, d1_done_changed done) {
    d1_arg_changed arg = bench_changed_arg(from_ms, page);
    return bench_open_call(D1_OP_RESV_CHANGED, &arg) && ended_ok(&done);
}

static void t_changed_rows_move_the_cursor_forward_only(ctest_t *test) {
    d1_arg_changed next;
    uint8_t identity[D1_ID_BYTES];
    CHECK(test, d1_sync_bench_reset() && changed_rows(5000, 0, bench_changed_done(D1_SYNC_RESV_PAGE, 9000, 4)));
    d1_sync_bench_id(4, identity);
    CHECK_EQ_I64(test, state()->cursor_ms, 9000);
    CHECK(test, memcmp(state()->cursor_id, identity, sizeof identity) == 0);
    memcpy(&next, stream(D1_SYNC_STREAM_RESV_CHANGED)->next, sizeof next);
    CHECK_EQ_I64(test, next.from_ms, 9000);
    CHECK(test, memcmp(next.from_id, identity, sizeof identity) == 0);
    CHECK_EQ_U64(test, next.page, 1);
    CHECK(test, changed_rows(9000, 1, bench_changed_done(3, 8000, LAST_TAG)));
    CHECK_EQ_I64(test, state()->cursor_ms, 9000);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_CHANGED)->going, D1_SYNC_GOING_NO);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_CHANGED), D1_SYNC_RESV_PERIOD_S);
    CHECK(test, changed_rows(9000, 0, bench_changed_done(1, 9000, 6)));
    d1_sync_bench_id(6, identity);
    CHECK(test, memcmp(state()->cursor_id, identity, sizeof identity) == 0);
    CHECK(test, changed_rows(9000, 0, bench_changed_done(0, 0, 0)));
    CHECK_EQ_I64(test, state()->cursor_ms, 9000);
}

static void t_a_whole_table_pull_completes_the_reconcile(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.stream[D1_SYNC_STREAM_RESV_ALL].skipped = 2;
    image.left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_ALL] = FAR_DUE;
    image.left_s[D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_MISSING] = FAR_DUE;
    CHECK(test, d1_sync_bench_preset(&image) && changed_rows(0, 0, bench_changed_done(D1_SYNC_RESV_PAGE, 9000, 4)));
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_ALL), FAR_DUE);
    CHECK(test, changed_rows(9000, 1, bench_changed_done(2, 9500, 5)));
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_ALL), D1_SYNC_RECONCILE_PERIOD_S);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_ALL)->skipped_last, 2);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_MISSING), 0);
    CHECK(test, d1_sync_bench_reset() && with_due(D1_SYNC_STREAM_RESV_ALL, FAR_DUE));
    CHECK(test, changed_rows(5000, 0, bench_changed_done(2, 9500, 5)));
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_ALL), FAR_DUE);
}

static void t_completing_the_reconcile_makes_the_missing_check_due(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && with_due(D1_SYNC_STREAM_RESV_MISSING, FAR_DUE));
    CHECK(test, page_rows(D1_OP_RESV_ALL, 0, 4, 0));
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_MISSING), 0);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_ALL), D1_SYNC_RECONCILE_PERIOD_S);
}

static bool missing_page(uint8_t from_lowest, uint16_t count) {
    d1_arg_missing arg;
    d1_done_missing done;
    memset(&arg, 0, sizeof arg);
    memset(&done, 0, sizeof done);
    arg.from_lowest = from_lowest;
    arg.count = count;
    d1_sync_bench_id(UPTO_TAG, arg.upto);
    done.verdict = D1_DONE_ROWS;
    return bench_open_call(D1_OP_RESV_MISSING, &arg) && ended_ok(&done);
}

static void t_a_full_missing_range_continues_after_its_last_id(ctest_t *test) {
    d1_arg_missing next;
    uint8_t upto[D1_ID_BYTES];
    CHECK(test, d1_sync_bench_reset() && missing_page(1, D1_SYNC_MISSING_PAGE));
    memcpy(&next, stream(D1_SYNC_STREAM_RESV_MISSING)->next, sizeof next);
    d1_sync_bench_id(UPTO_TAG, upto);
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_MISSING)->going, D1_SYNC_GOING_PAGES);
    CHECK_EQ_U64(test, next.from_lowest, 0);
    CHECK(test, memcmp(next.after, upto, sizeof upto) == 0);
    CHECK(test, missing_page(0, 12));
    CHECK_EQ_U64(test, stream(D1_SYNC_STREAM_RESV_MISSING)->going, D1_SYNC_GOING_NO);
    CHECK_EQ_U64(test, due(D1_SYNC_STREAM_RESV_MISSING), D1_SYNC_RECONCILE_PERIOD_S);
}

static bool change_answer(uint16_t operation, uint8_t rounds, uint8_t verdict) {
    d1_arg_change arg = bench_change_arg(BENCH_CHANGE, rounds);
    d1_done_change done = bench_change_done(verdict, BENCH_CHANGE);
    return bench_open_call(operation, &arg) && ended_ok(&done);
}

static bool push_settled(void) {
    return state()->push_change == 0 && state()->push_rounds == 0 && state()->push_phase == D1_SYNC_PHASE_CHECK &&
           state()->left_s[D1_SYNC_COUNT_PUSH] == 0;
}

static void t_a_settled_check_or_write_clears_the_push(ctest_t *test) {
    static const uint16_t operations[] = {D1_OP_CHECK, D1_OP_PUSH};
    static const uint8_t verdicts[] = {D1_DONE_APPLIED, D1_DONE_FAILED};
    for (uint32_t operation = 0; operation < 2; operation++) {
        for (uint32_t verdict = 0; verdict < 2; verdict++) {
            CHECK(test, d1_sync_bench_reset() && change_answer(operations[operation], 1, verdicts[verdict]));
            CHECK(test, push_settled());
        }
    }
}

static void t_a_check_not_applied_writes_now_or_after_a_wait(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *state();
    image.streak = 2;
    CHECK(test, d1_sync_bench_preset(&image) && change_answer(D1_OP_CHECK, 0, D1_DONE_NOT_APPLIED));
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_PUSH);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], 0);
    CHECK_EQ_U64(test, state()->streak, 2);
    CHECK(test, change_answer(D1_OP_CHECK, 2, D1_DONE_NOT_APPLIED));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], 120);
}

static void t_an_unsure_write_is_checked_at_once_with_one_more_round(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && change_answer(D1_OP_PUSH, 1, D1_DONE_UNSURE));
    CHECK_EQ_U64(test, state()->push_phase, D1_SYNC_PHASE_CHECK);
    CHECK_EQ_U64(test, state()->push_rounds, 2);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_PUSH], 0);
    CHECK_EQ_U64(test, state()->streak, 0);
}

CTEST_SUITE("d1_sync_verdict", {"a_full_page_asks_for_the_next_page", t_a_full_page_asks_for_the_next_page},
            {"a_short_page_completes_the_pull", t_a_short_page_completes_the_pull},
            {"a_pull_stops_at_its_page_limit", t_a_pull_stops_at_its_page_limit},
            {"an_empty_listing_refused_completes_the_pull", t_an_empty_listing_refused_completes_the_pull},
            {"no_verdict_is_a_failure", t_no_verdict_is_a_failure},
            {"changed_rows_move_the_cursor_forward_only", t_changed_rows_move_the_cursor_forward_only},
            {"a_whole_table_pull_completes_the_reconcile", t_a_whole_table_pull_completes_the_reconcile},
            {"completing_the_reconcile_makes_the_missing_check_due",
             t_completing_the_reconcile_makes_the_missing_check_due},
            {"a_full_missing_range_continues_after_its_last_id", t_a_full_missing_range_continues_after_its_last_id},
            {"a_settled_check_or_write_clears_the_push", t_a_settled_check_or_write_clears_the_push},
            {"a_check_not_applied_writes_now_or_after_a_wait", t_a_check_not_applied_writes_now_or_after_a_wait},
            {"an_unsure_write_is_checked_at_once_with_one_more_round",
             t_an_unsure_write_is_checked_at_once_with_one_more_round})
