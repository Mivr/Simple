#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_direct.h"

enum {
    WALK_ROWS_MAX = D1_PARSE_SLICE_ROWS * D1_PARSE_SLICES_MAX,
    SERIES_SLICES = 4,
    START_BY_S = 5,
    ANSWER_S = 15,
    LOST_S = 35,
    RETRY_SECONDS = 240,
    EVENTS_OVER = 70,
    BRANDS = 2
};

static const char prefix[] = "3a3a3a3a-0000-4000-8000-00000000";
static const char event_prefix[] = "e1e1e1e1-2222-4333-8444-00000000";

static fx_row rows[WALK_ROWS_MAX + 1];

static d1_arg_page page_arg(uint16_t page) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = D1_PAGE_GAPS_OK;
    return arg;
}

static core_str_t series_body(size_t count) {
    for (size_t place = 0; place < count; place++) {
        rows[place] = fx_series_row(fx_quoted(fx_numbered_id(prefix, place + 1)), "\"Серия\"");
    }
    return fx_answer(rows, count);
}

static uint32_t offset_of_row(core_str_t body, size_t number) {
    const char *ident = fx_numbered_id(prefix, number);
    size_t length = strlen(ident);
    for (size_t place = 1; place + length <= body.len; place++) {
        if (memcmp(body.ptr + place, ident, length) == 0) return (uint32_t)(place - strlen("{\"id\":\""));
    }
    return 0;
}

static d1_parse_next next_at(uint32_t nth) {
    d1_parse_next next;
    const unsigned char *record = direct_record(D1_PARSE_NEXT, nth, NULL, NULL);
    memset(&next, 0xEE, sizeof next);
    if (record != NULL) memcpy(&next, record, sizeof next);
    return next;
}

static void t_a_page_over_one_slice_walks_one_slice_per_tick(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    core_str_t body;
    static d1_parse_next next;
    static outcall_answered answered;
    CHECK(test, d1_parse_direct_open());
    body = series_body(D1_PARSE_SERIES_PAGE);
    CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
    answered = direct_answered_of();
    CHECK(test, d1_parse_direct_answered(&answered, body));
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SLICE_ROWS);
    next = next_at(0);
    CHECK_EQ_U64(test, next.go_seq, direct_walk()->active);
    CHECK_EQ_U64(test, next.call, BENCH_CALL);
    CHECK_EQ_U64(test, next.operation, D1_OP_SERIES);
    CHECK_EQ_U64(test, next.phase, 0);
    CHECK_EQ_U64(test, next.rows, D1_PARSE_SLICE_ROWS);
    CHECK_EQ_U64(test, next.offset, offset_of_row(body, D1_PARSE_SLICE_ROWS + 1));
    CHECK_EQ_MEM(test, next.hash, sizeof next.hash, answered.blob_hash, sizeof answered.blob_hash);
    CHECK_EQ_MEM(test, next.arg, sizeof next.arg, &arg, sizeof arg);
    CHECK_EQ_U64(test, direct_walk()->walking, 1);
    CHECK(test, direct_tick());
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), 2 * D1_PARSE_SLICE_ROWS);
    CHECK_EQ_U64(test, next_at(1).rows, 2 * D1_PARSE_SLICE_ROWS);
    CHECK(test, direct_tick() && direct_tick());
    CHECK(test, direct_result(NULL));
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_PARSE_NEXT), SERIES_SLICES - 1);
    CHECK_EQ_U64(test, direct_walk()->walking, 0);
}

static void t_every_row_is_put_once_in_order_across_slices(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    d1_done_page done;
    outcall_result result;
    CHECK(test, d1_parse_direct_open());
    CHECK_EQ_U64(test, direct_walk_call(D1_OP_SERIES, &arg, series_body(D1_PARSE_SERIES_PAGE), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SERIES_PAGE);
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP), D1_PARSE_SERIES_PAGE);
    for (uint32_t place = 0; place < D1_PARSE_SERIES_PAGE; place++) {
        uint8_t want[D1_ID_BYTES];
        const unsigned char *record = direct_record(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, place, NULL, NULL);
        fx_id(fx_numbered_id(prefix, place + 1), want);
        CHECK(test, record != NULL && memcmp(record, want, sizeof want) == 0);
    }
    CHECK(test, direct_result(&result));
    CHECK_EQ_U64(test, result.commands, 2 * D1_PARSE_SERIES_PAGE);
    CHECK_EQ_U64(test, result.http_status, BENCH_HTTP_OK);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done.rows, D1_PARSE_SERIES_PAGE);
}

static void t_a_resume_offset_that_misses_its_row_is_a_bad_answer(ctest_t *test) {
    static const int32_t moves[2] = {1, -1};
    d1_arg_page arg = page_arg(0);
    static d1_parse_next next;
    static outcall_result result;
    for (size_t index = 0; index < 2; index++) {
        CHECK(test, d1_parse_direct_open());
        CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
        CHECK(test, direct_answer_blob(series_body(D1_PARSE_SERIES_PAGE)));
        next = next_at(0);
        next.offset = (uint32_t)((int32_t)next.offset + moves[index]);
        CHECK(test, d1_parse_direct_fold(D1_PARSE_NEXT, &next, sizeof next) != 0);
        CHECK(test, direct_tick());
        CHECK(test, direct_result(&result));
        CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SLICE_ROWS);
    }
}

static void t_the_longest_page_ends_before_the_queue_counts_it_lost(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    d1_done_page done;
    CHECK(test, d1_parse_direct_open());
    CHECK_EQ_U64(test, direct_walk_call(D1_OP_SERIES, &arg, series_body(WALK_ROWS_MAX), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.rows, WALK_ROWS_MAX);
    CHECK_EQ_U64(test, direct_ticks(), D1_PARSE_SLICES_MAX - 1);
    CHECK(test, START_BY_S + ANSWER_S + 1 + direct_ticks() <= LOST_S);
    CHECK_EQ_U64(test, direct_most_windows(), 1);
}

static void t_a_walk_over_thirteen_slices_is_a_bad_answer(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    CHECK(test, d1_parse_direct_open());
    CHECK_EQ_U64(test, direct_walk_call(D1_OP_SERIES, &arg, series_body(WALK_ROWS_MAX + 1), NULL),
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, direct_ticks(), D1_PARSE_SLICES_MAX - 1);
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_PARSE_NEXT), D1_PARSE_SLICES_MAX - 1);
    CHECK_EQ_U64(test, direct_walk()->walking, 0);
}

static void t_a_walk_result_keeps_the_retry_after_of_its_answer(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    outcall_answered answered;
    outcall_result result;
    CHECK(test, d1_parse_direct_open());
    CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
    answered = direct_answered_of();
    answered.retry_after_s = RETRY_SECONDS;
    CHECK(test, d1_parse_direct_answered(&answered, series_body(D1_PARSE_SERIES_PAGE)));
    while (!direct_result(NULL) && direct_ticks() < D1_PARSE_SLICES_MAX) CHECK(test, direct_tick());
    CHECK(test, direct_result(&result));
    CHECK_EQ_U64(test, result.retry_after_s, RETRY_SECONDS);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
}

static void t_a_missing_blob_on_a_later_tick_is_a_bad_answer(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    unsigned char other[OUTCALL_HASH_BYTES];
    outcall_result result;
    CHECK(test, d1_parse_direct_open());
    CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
    CHECK(test, direct_answer_blob(series_body(D1_PARSE_SERIES_PAGE)));
    memset(other, 0x11, sizeof other);
    direct_blob(fx_text("{}"), other);
    CHECK(test, direct_tick());
    CHECK(test, direct_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK(test, direct_tick());
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_OUTCALL_RESULT), 1);
}

static void t_an_answer_while_a_walk_is_open_is_ignored(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    CHECK(test, d1_parse_direct_open());
    CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
    CHECK(test, direct_answer_blob(series_body(D1_PARSE_SERIES_PAGE)));
    CHECK(test, direct_answer_blob(series_body(D1_PARSE_SERIES_PAGE)));
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_PARSE_NEXT), 1);
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SLICE_ROWS);
}

static void t_a_refused_slice_is_emitted_again_on_the_next_tick(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    static d1_parse_walk before;
    CHECK(test, d1_parse_direct_open());
    CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
    CHECK(test, direct_answer_blob(series_body(D1_PARSE_SERIES_PAGE)));
    before = *direct_walk();
    direct_refuse_at(5);
    CHECK(test, !direct_tick());
    CHECK(test, direct_walk()->step_first > before.step_first);
    before.step_first = direct_walk()->step_first;
    CHECK_EQ_U64(test, direct_walk()->wake_s, 0);
    before.wake_s = 0;
    CHECK_EQ_MEM(test, direct_walk(), sizeof before, &before, sizeof before);
    direct_refuse_at(0);
    CHECK(test, direct_tick());
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), 2 * D1_PARSE_SLICE_ROWS);
    CHECK_EQ_U64(test, next_at(1).rows, 2 * D1_PARSE_SLICE_ROWS);
}

static void t_a_lost_call_closes_the_walk(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    outcall_done lost;
    CHECK(test, d1_parse_direct_open());
    CHECK(test, d1_parse_direct_go(D1_OP_SERIES, &arg) != 0);
    CHECK(test, direct_answer_blob(series_body(D1_PARSE_SERIES_PAGE)));
    memset(&lost, 0, sizeof lost);
    lost.call = BENCH_CALL;
    lost.outcome = OUTCALL_OUTCOME_LOST;
    CHECK(test, d1_parse_direct_fold(D1_OUTCALL_DONE, &lost, sizeof lost) != 0);
    CHECK_EQ_U64(test, direct_walk()->walking, 0);
    CHECK(test, direct_tick());
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_OUTCALL_RESULT), 0);
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_PARSE_NEXT), 1);
}

static void t_brands_are_put_once_per_walk(ctest_t *test) {
    d1_arg_page arg = page_arg(0);
    d1_done_page done;
    CHECK(test, d1_parse_direct_open());
    for (size_t place = 0; place < EVENTS_OVER; place++) {
        rows[place] = fx_event_row(fx_quoted(fx_numbered_id(event_prefix, place + 1)));
    }
    CHECK_EQ_U64(test, direct_walk_call(D1_OP_EVENTS, &arg, fx_answer(rows, EVENTS_OVER), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND), BRANDS);
    CHECK_EQ_U64(test, d1_parse_direct_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), EVENTS_OVER);
    CHECK_EQ_U64(test, done.rows, EVENTS_OVER);
}

CTEST_SUITE("d1_parse_walk",
            {"a_page_over_one_slice_walks_one_slice_per_tick", t_a_page_over_one_slice_walks_one_slice_per_tick},
            {"every_row_is_put_once_in_order_across_slices", t_every_row_is_put_once_in_order_across_slices},
            {"a_resume_offset_that_misses_its_row_is_a_bad_answer",
             t_a_resume_offset_that_misses_its_row_is_a_bad_answer},
            {"the_longest_page_ends_before_the_queue_counts_it_lost",
             t_the_longest_page_ends_before_the_queue_counts_it_lost},
            {"a_walk_over_thirteen_slices_is_a_bad_answer", t_a_walk_over_thirteen_slices_is_a_bad_answer},
            {"a_walk_result_keeps_the_retry_after_of_its_answer", t_a_walk_result_keeps_the_retry_after_of_its_answer},
            {"a_missing_blob_on_a_later_tick_is_a_bad_answer", t_a_missing_blob_on_a_later_tick_is_a_bad_answer},
            {"an_answer_while_a_walk_is_open_is_ignored", t_an_answer_while_a_walk_is_open_is_ignored},
            {"a_refused_slice_is_emitted_again_on_the_next_tick",
             t_a_refused_slice_is_emitted_again_on_the_next_tick},
            {"a_lost_call_closes_the_walk", t_a_lost_call_closes_the_walk},
            {"brands_are_put_once_per_walk", t_brands_are_put_once_per_walk})
