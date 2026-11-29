#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { NOW = DFX_NOW, LATER = DFX_NOW + 4 };

static void fresh(void) {
    memset(&dfx_state, 0, sizeof dfx_state);
}

static void ended_ok(const void *arg48) {
    club_net_done_t done;
    ev_t event;
    memset(&done, 0, sizeof done);
    done.call = dfx_state.run.call;
    done.op = dfx_state.run.op;
    done.adapter = CLUB_ADAPTER_D1;
    done.http_status = 200;
    done.now_utc = LATER;
    memcpy(done.arg, arg48, sizeof done.arg);
    event = dfx_ev_signal(D1_ENDED, &done, sizeof done);
    d1sync_fold(&dfx_state, &event);
}

static const d1sync_stream_t *stream(uint8_t which) {
    return &dfx_state.run.stream[which];
}

static void page_call(uint16_t operation, uint16_t page) {
    d1_arg_page_t arg = dfx_page_arg(page, D1_PAGE_GAPS_OK);
    dfx_start(operation, &arg, NOW);
}

static void page_rows(uint16_t operation, uint16_t page, uint16_t rows, uint16_t skipped) {
    d1_done_page_t done = dfx_page_done(D1_DONE_ROWS, rows, 9);
    done.skipped = skipped;
    page_call(operation, page);
    ended_ok(&done);
}

static void t_a_full_page_asks_for_the_next_page(ctest_t *t) {
    d1_arg_page_t next;
    uint8_t last[16];
    fresh();
    page_rows(D1_OP_EVENTS, 0, D1_EVENTS_PAGE, 2);
    memcpy(&next, stream(D1_STREAM_EVENTS)->next, sizeof next);
    dfx_id(9, last);
    CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->going, 1);
    CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->pages, 1);
    CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->skipped, 2);
    CHECK_EQ_U64(t, next.page, 1);
    CHECK_EQ_U64(t, next.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
    CHECK_EQ_MEM(t, next.after_row, 16, last, 16);
    CHECK_EQ_MEM(t, next.after_issued, 16, last, 16);
}

static void t_a_short_page_completes_the_pull(ctest_t *t) {
    fresh();
    page_rows(D1_OP_SERIES, 0, D1_SERIES_PAGE, 1);
    page_rows(D1_OP_SERIES, 1, 7, 3);
    CHECK_EQ_U64(t, stream(D1_STREAM_SERIES)->going, 0);
    CHECK_EQ_I64(t, stream(D1_STREAM_SERIES)->done_utc, LATER);
    CHECK_EQ_I64(t, stream(D1_STREAM_SERIES)->due_utc, LATER + D1_CALENDAR_PERIOD_S);
    CHECK_EQ_U64(t, stream(D1_STREAM_SERIES)->skipped_last, 4);
    CHECK_EQ_U64(t, stream(D1_STREAM_SERIES)->pages, 2);
}

static bool completes_after(uint16_t operation, uint8_t which, uint16_t limit, uint16_t pages_max) {
    uint16_t page;
    fresh();
    for (page = 0; page + 1u < pages_max; page++) {
        page_rows(operation, page, limit, 0);
        if (stream(which)->going == 0) return false;
    }
    page_rows(operation, page, limit, 0);
    return stream(which)->going == 0 && stream(which)->pages == pages_max;
}

static void t_a_pull_stops_at_its_page_limit(ctest_t *t) {
    CHECK(t, completes_after(D1_OP_EVENTS, D1_STREAM_EVENTS, D1_EVENTS_PAGE, D1_EVENTS_PAGES_MAX));
    CHECK(t, completes_after(D1_OP_SERIES, D1_STREAM_SERIES, D1_SERIES_PAGE, D1_SERIES_PAGES_MAX));
    CHECK(t, completes_after(D1_OP_RESV_ALL, D1_STREAM_RESV_ALL, D1_RESV_PAGE, D1_RESV_PAGES_MAX));
}

static void t_an_empty_listing_refused_completes_with_a_bad_answer(ctest_t *t) {
    d1_done_page_t done = dfx_page_done(D1_DONE_EMPTY_REFUSED, 0, 1);
    fresh();
    page_call(D1_OP_EVENTS, 0);
    ended_ok(&done);
    CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->going, 0);
    CHECK_EQ_I64(t, stream(D1_STREAM_EVENTS)->due_utc, LATER + D1_CALENDAR_PERIOD_S);
    CHECK_EQ_U64(t, dfx_state.run.outcome, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(t, dfx_state.run.last_failure_utc, LATER);
    CHECK_EQ_U64(t, dfx_state.run.streak, 0);
}

static void t_no_verdict_is_a_failure_with_a_bad_answer(ctest_t *t) {
    d1_done_page_t done = dfx_page_done(D1_DONE_NONE, 0, 1);
    d1_done_change_t change = dfx_change_done(D1_DONE_NONE, 5);
    d1_arg_change_t arg = dfx_change_arg(5, 0);
    fresh();
    page_call(D1_OP_RESV_ALL, 0);
    ended_ok(&done);
    CHECK_EQ_U64(t, dfx_state.run.streak, 1);
    CHECK_EQ_U64(t, dfx_state.run.outcome, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, stream(D1_STREAM_RESV_ALL)->going, 0);
    dfx_start(D1_OP_PUSH, &arg, NOW);
    ended_ok(&change);
    CHECK_EQ_U64(t, dfx_state.run.streak, 1);
    CHECK_EQ_U64(t, dfx_state.run.push.phase, D1_PHASE_CHECK);
}

static void changed_rows(int64_t from_ms, uint16_t page, uint16_t rows, int64_t last_ms, uint8_t tag) {
    d1_arg_changed_t arg = dfx_changed_arg(from_ms, page);
    d1_done_changed_t done = dfx_changed_done(rows, last_ms, tag);
    dfx_start(D1_OP_RESV_CHANGED, &arg, NOW);
    ended_ok(&done);
}

static void t_changed_rows_move_the_cursor_forward_only(ctest_t *t) {
    d1_arg_changed_t next;
    uint8_t id_bytes[16];
    fresh();
    changed_rows(5000, 0, D1_RESV_PAGE, 9000, 4);
    dfx_id(4, id_bytes);
    CHECK_EQ_I64(t, dfx_state.cursor.k_ms, 9000);
    CHECK_EQ_MEM(t, dfx_state.cursor.id, 16, id_bytes, 16);
    memcpy(&next, stream(D1_STREAM_RESV_CHANGED)->next, sizeof next);
    CHECK_EQ_I64(t, next.from_ms, 9000);
    CHECK_EQ_MEM(t, next.from_id, 16, id_bytes, 16);
    CHECK_EQ_U64(t, next.page, 1);
    changed_rows(9000, 1, 3, 8000, 9);
    CHECK_EQ_I64(t, dfx_state.cursor.k_ms, 9000);
    CHECK_EQ_U64(t, stream(D1_STREAM_RESV_CHANGED)->going, 0);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_CHANGED)->due_utc, LATER + D1_RESV_PERIOD_S);
    changed_rows(9000, 0, 1, 9000, 6);
    dfx_id(6, id_bytes);
    CHECK_EQ_MEM(t, dfx_state.cursor.id, 16, id_bytes, 16);
    changed_rows(9000, 0, 0, 0, 0);
    CHECK_EQ_I64(t, dfx_state.cursor.k_ms, 9000);
}

static void t_a_whole_table_pull_completes_the_reconcile(ctest_t *t) {
    fresh();
    dfx_state.run.stream[D1_STREAM_RESV_ALL].skipped = 2;
    dfx_state.run.stream[D1_STREAM_RESV_MISSING].due_utc = NOW + 5000;
    changed_rows(0, 0, D1_RESV_PAGE, 9000, 4);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_ALL)->done_utc, 0);
    changed_rows(9000, 1, 2, 9500, 5);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_ALL)->done_utc, LATER);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_ALL)->due_utc, LATER + D1_RECONCILE_PERIOD_S);
    CHECK_EQ_U64(t, stream(D1_STREAM_RESV_ALL)->skipped_last, 2);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_MISSING)->due_utc, LATER);
    fresh();
    changed_rows(5000, 0, 2, 9500, 5);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_ALL)->done_utc, 0);
}

static void t_completing_the_reconcile_makes_the_missing_check_due(ctest_t *t) {
    fresh();
    dfx_state.run.stream[D1_STREAM_RESV_MISSING].due_utc = NOW + 5000;
    page_rows(D1_OP_RESV_ALL, 0, 4, 0);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_MISSING)->due_utc, LATER);
}

static void missing_page(uint8_t from_lowest, uint16_t count) {
    d1_arg_missing_t arg;
    d1_done_missing_t done;
    memset(&arg, 0, sizeof arg);
    memset(&done, 0, sizeof done);
    arg.from_lowest = from_lowest;
    arg.count = count;
    dfx_id(77, arg.upto);
    done.verdict = D1_DONE_ROWS;
    dfx_start(D1_OP_RESV_MISSING, &arg, NOW);
    ended_ok(&done);
}

static void t_a_full_missing_range_continues_after_its_last_id(ctest_t *t) {
    d1_arg_missing_t next;
    uint8_t upto[16];
    fresh();
    missing_page(1, D1_MISSING_PAGE);
    memcpy(&next, stream(D1_STREAM_RESV_MISSING)->next, sizeof next);
    dfx_id(77, upto);
    CHECK_EQ_U64(t, stream(D1_STREAM_RESV_MISSING)->going, 1);
    CHECK_EQ_U64(t, next.from_lowest, 0);
    CHECK_EQ_MEM(t, next.after, 16, upto, 16);
    missing_page(0, 12);
    CHECK_EQ_U64(t, stream(D1_STREAM_RESV_MISSING)->going, 0);
    CHECK_EQ_I64(t, stream(D1_STREAM_RESV_MISSING)->due_utc, LATER + D1_RECONCILE_PERIOD_S);
}

static void change_answer(uint16_t operation, uint8_t rounds, uint8_t verdict) {
    d1_arg_change_t arg = dfx_change_arg(5, rounds);
    d1_done_change_t done = dfx_change_done(verdict, 5);
    dfx_start(operation, &arg, NOW);
    ended_ok(&done);
}

static bool push_settled(void) {
    return dfx_state.run.push.change == 0 && dfx_state.run.push.rounds == 0 && dfx_state.run.push.phase == 0 &&
           dfx_state.run.push.next_utc == 0;
}

static void t_a_settled_check_or_write_clears_the_push(ctest_t *t) {
    static const uint16_t ops[] = {D1_OP_CHECK, D1_OP_PUSH};
    static const uint8_t verdicts[] = {D1_DONE_APPLIED, D1_DONE_FAILED};
    size_t operation, verdict;
    for (operation = 0; operation < 2; operation++) {
        for (verdict = 0; verdict < 2; verdict++) {
            fresh();
            change_answer(ops[operation], 1, verdicts[verdict]);
            CHECK(t, push_settled());
        }
    }
}

static void t_a_check_not_applied_writes_now_or_after_a_wait(ctest_t *t) {
    fresh();
    dfx_state.run.streak = 2;
    change_answer(D1_OP_CHECK, 0, D1_DONE_NOT_APPLIED);
    CHECK_EQ_U64(t, dfx_state.run.push.phase, D1_PHASE_PUSH);
    CHECK_EQ_I64(t, dfx_state.run.push.next_utc, LATER);
    CHECK_EQ_U64(t, dfx_state.run.streak, 2);
    change_answer(D1_OP_CHECK, 2, D1_DONE_NOT_APPLIED);
    CHECK_EQ_I64(t, dfx_state.run.push.next_utc, LATER + 120);
}

static void t_an_unsure_write_is_checked_at_once_with_one_more_round(ctest_t *t) {
    fresh();
    change_answer(D1_OP_PUSH, 1, D1_DONE_UNSURE);
    CHECK_EQ_U64(t, dfx_state.run.push.phase, D1_PHASE_CHECK);
    CHECK_EQ_U64(t, dfx_state.run.push.rounds, 2);
    CHECK_EQ_I64(t, dfx_state.run.push.next_utc, LATER);
    CHECK_EQ_U64(t, dfx_state.run.streak, 0);
}

CTEST_SUITE("d1sync_verdict", {"a_full_page_asks_for_the_next_page", t_a_full_page_asks_for_the_next_page},
            {"a_short_page_completes_the_pull", t_a_short_page_completes_the_pull},
            {"a_pull_stops_at_its_page_limit", t_a_pull_stops_at_its_page_limit},
            {"an_empty_listing_refused_completes_with_a_bad_answer",
             t_an_empty_listing_refused_completes_with_a_bad_answer},
            {"no_verdict_is_a_failure_with_a_bad_answer", t_no_verdict_is_a_failure_with_a_bad_answer},
            {"changed_rows_move_the_cursor_forward_only", t_changed_rows_move_the_cursor_forward_only},
            {"a_whole_table_pull_completes_the_reconcile", t_a_whole_table_pull_completes_the_reconcile},
            {"completing_the_reconcile_makes_the_missing_check_due",
             t_completing_the_reconcile_makes_the_missing_check_due},
            {"a_full_missing_range_continues_after_its_last_id", t_a_full_missing_range_continues_after_its_last_id},
            {"a_settled_check_or_write_clears_the_push", t_a_settled_check_or_write_clears_the_push},
            {"a_check_not_applied_writes_now_or_after_a_wait", t_a_check_not_applied_writes_now_or_after_a_wait},
            {"an_unsure_write_is_checked_at_once_with_one_more_round",
             t_an_unsure_write_is_checked_at_once_with_one_more_round})
