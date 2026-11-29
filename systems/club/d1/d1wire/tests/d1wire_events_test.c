#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, BRANDS = 2, PER_ROW = 5 };

static const char prefix[] = "11111111-2222-4333-8444-00000000";
static const char winter_name[] = "\"Зимна нощ / Winter Night\"";

static d1_arg_page_t page_arg(uint16_t page, uint8_t flags) {
    d1_arg_page_t arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = flags;
    return arg;
}

static club_net_outcome_t parse_events(const d1_arg_page_t *arg, core_str_t body, d1_done_page_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    club_net_wanted_t wanted = d1fx_wanted(D1_OP_EVENTS, arg, sizeof *arg);
    club_net_outcome_t outcome = d1fx_parse(&wanted, HTTP_OK, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static bool ready(void) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    d1fx_forget_commands();
    return true;
}

static d1fx_row_t winter_row(size_t number) {
    d1fx_row_t row = d1fx_event_row(d1fx_quoted(d1fx_numbered_id(prefix, number)));
    row.value[D1FX_COL_NAME] = winter_name;
    return row;
}

static cal_event_core_t winter_core(size_t number) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    d1fx_id(d1fx_numbered_id(prefix, number), core.id);
    core.start_utc = D1FX_EVENT_START;
    core.end_utc = D1FX_EVENT_END;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return core;
}

static cal_event_text_t text_of(size_t number, const char *text) {
    cal_event_text_t out;
    memset(&out, 0, sizeof out);
    d1fx_id(d1fx_numbered_id(prefix, number), out.id);
    memcpy(out.text, text, strlen(text));
    return out;
}

static cal_gap_t gap_of(const char *after, const char *before, uint8_t bounds) {
    cal_gap_t gap;
    memset(&gap, 0, sizeof gap);
    if (after != NULL) d1fx_id(after, gap.after);
    if (before != NULL) d1fx_id(before, gap.before);
    gap.bounds = bounds;
    return gap;
}

static bool row_commands_at(size_t pos, size_t number, const char *after) {
    static cal_event_core_t core;
    static cal_event_text_t name, slug;
    static cal_event_series_t series;
    static cal_gap_t gap;
    core = winter_core(number);
    name = text_of(number, "Зимна нощ / Winter Night");
    slug = text_of(number, "-winter-night-12-05");
    gap = gap_of(after, d1fx_numbered_id(prefix, number), after == NULL ? CAL_GAP_FROM_LOWEST : 0);
    memset(&series, 0, sizeof series);
    memcpy(series.id, core.id, sizeof series.id);
    return d1fx_command_is(pos, CAL_PUT_EVENT, &core, sizeof core) &&
           d1fx_command_is(pos + 1, CAL_PUT_NAME, &name, sizeof name) &&
           d1fx_command_is(pos + 2, CAL_PUT_SLUG, &slug, sizeof slug) &&
           d1fx_command_is(pos + 3, CAL_PUT_EVENT_SERIES, &series, sizeof series) &&
           d1fx_command_is(pos + 4, CAL_DROP_EVENT_GAP, &gap, sizeof gap);
}

static void t_page_zero_puts_brands_then_five_commands_per_row_and_a_final_gap(ctest_t *t) {
    static d1fx_row_t rows[1];
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page_t done;
    cal_gap_t last = gap_of(d1fx_numbered_id(prefix, 7), NULL, CAL_GAP_TO_HIGHEST);
    CHECK(t, ready());
    rows[0] = winter_row(7);
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS + PER_ROW + 1);
    CHECK(t, d1fx_command_is(0, CAL_PUT_BRAND, &d1fx_session()->brand[0].brand, sizeof(cal_brand_t)));
    CHECK(t, d1fx_command_is(1, CAL_PUT_BRAND, &d1fx_session()->brand[1].brand, sizeof(cal_brand_t)));
    CHECK(t, row_commands_at(BRANDS, 7, NULL));
    CHECK(t, d1fx_command_is(BRANDS + PER_ROW, CAL_DROP_EVENT_GAP, &last, sizeof last));
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(t, done.rows, 1);
    CHECK_EQ_U64(t, done.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_later_page_puts_no_brands(ctest_t *t) {
    static d1fx_row_t rows[1];
    d1_arg_page_t arg = page_arg(1, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
    d1_done_page_t done;
    CHECK(t, ready());
    d1fx_id(d1fx_numbered_id(prefix, 3), arg.after_row);
    d1fx_id(d1fx_numbered_id(prefix, 2), arg.after_issued);
    rows[0] = winter_row(7);
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_count_type(CAL_PUT_BRAND), 0);
    CHECK(t, row_commands_at(0, 7, d1fx_numbered_id(prefix, 2)));
    CHECK_EQ_U64(t, d1fx_n_commands(), PER_ROW + 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static core_str_t full_page(size_t first) {
    static d1fx_row_t rows[D1_EVENTS_PAGE];
    for (size_t pos = 0; pos < D1_EVENTS_PAGE; pos++) rows[pos] = winter_row(first + pos);
    return d1fx_answer(rows, D1_EVENTS_PAGE);
}

static void t_gaps_continue_across_two_pages_from_the_last_issued_id(ctest_t *t) {
    static d1fx_row_t rows[1];
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page_t done;
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_events(&arg, full_page(100), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.rows, D1_EVENTS_PAGE);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS + PER_ROW * D1_EVENTS_PAGE);
    CHECK(t, row_commands_at(BRANDS + PER_ROW, 101, d1fx_numbered_id(prefix, 100)));
    arg = page_arg(1, done.flags);
    memcpy(arg.after_row, done.last_row, sizeof arg.after_row);
    memcpy(arg.after_issued, done.last_issued, sizeof arg.after_issued);
    d1fx_forget_commands();
    rows[0] = winter_row(200);
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(rows, 1), &done), CLUB_NET_OK);
    CHECK(t, row_commands_at(0, 200, d1fx_numbered_id(prefix, 149)));
    CHECK_EQ_U64(t, d1fx_cal()->n_events, D1_EVENTS_PAGE + 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_skipped_row_is_swept_by_the_next_gap(ctest_t *t) {
    static d1fx_row_t rows[3];
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page_t done;
    CHECK(t, ready());
    rows[0] = winter_row(1);
    rows[1] = winter_row(2);
    rows[1].value[D1FX_COL_STATUS] = "\"live\"";
    rows[2] = winter_row(3);
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(rows, 3), &done), CLUB_NET_OK);
    CHECK(t, row_commands_at(BRANDS, 1, NULL));
    CHECK(t, row_commands_at(BRANDS + PER_ROW, 3, d1fx_numbered_id(prefix, 1)));
    CHECK_EQ_U64(t, done.rows, 3);
    CHECK_EQ_U64(t, done.skipped, 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_row_out_of_order_stops_every_later_gap(ctest_t *t) {
    static d1fx_row_t rows[3];
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page_t done;
    CHECK(t, ready());
    rows[0] = winter_row(1);
    rows[1] = winter_row(5);
    rows[2] = winter_row(3);
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(rows, 3), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS + PER_ROW + PER_ROW + PER_ROW - 1);
    CHECK_EQ_U64(t, d1fx_count_type(CAL_DROP_EVENT_GAP), 2);
    CHECK_EQ_U64(t, d1fx_count_type(CAL_PUT_EVENT), 3);
    CHECK_EQ_U64(t, done.flags, D1_PAGE_ISSUED_ANY);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_an_empty_listing_sweeps_only_with_empty_ok(ctest_t *t) {
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK);
    d1_done_page_t done;
    cal_gap_t all = gap_of(NULL, NULL, CAL_GAP_FROM_LOWEST | CAL_GAP_TO_HIGHEST);
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(NULL, 0), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS + 1);
    CHECK(t, d1fx_command_is(BRANDS, CAL_DROP_EVENT_GAP, &all, sizeof all));
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK(t, ready());
    arg.flags = D1_PAGE_GAPS_OK;
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(NULL, 0), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_EMPTY_REFUSED);
    CHECK_EQ_U64(t, d1fx_cal()->n_events, 2);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_full_page_whose_last_row_has_a_bad_id_is_a_bad_answer(ctest_t *t) {
    static d1fx_row_t rows[D1_EVENTS_PAGE];
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page_t done;
    CHECK(t, ready());
    for (size_t pos = 0; pos < D1_EVENTS_PAGE; pos++) rows[pos] = winter_row(pos);
    rows[D1_EVENTS_PAGE - 1].value[D1FX_COL_ID] = "\"not-an-id\"";
    CHECK_EQ_I64(t, parse_events(&arg, d1fx_answer(rows, D1_EVENTS_PAGE), &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_NONE);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_truncated_json_after_two_rows_keeps_their_puts_and_no_final_gap(ctest_t *t) {
    static d1fx_row_t rows[2];
    d1_arg_page_t arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page_t done;
    core_str_t body;
    CHECK(t, ready());
    rows[0] = winter_row(1);
    rows[1] = winter_row(2);
    d1fx_doc_start();
    d1fx_open_rows();
    d1fx_put_row(&rows[0]);
    d1fx_put_row(&rows[1]);
    d1fx_put(",{\"id\":\"11111111-2222");
    body = d1fx_doc();
    CHECK_EQ_I64(t, parse_events(&arg, body, &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS + 2 * PER_ROW);
    CHECK(t, row_commands_at(BRANDS + PER_ROW, 2, d1fx_numbered_id(prefix, 1)));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_events",
            {"page_zero_puts_brands_then_five_commands_per_row_and_a_final_gap",
             t_page_zero_puts_brands_then_five_commands_per_row_and_a_final_gap},
            {"a_later_page_puts_no_brands", t_a_later_page_puts_no_brands},
            {"gaps_continue_across_two_pages_from_the_last_issued_id",
             t_gaps_continue_across_two_pages_from_the_last_issued_id},
            {"a_skipped_row_is_swept_by_the_next_gap", t_a_skipped_row_is_swept_by_the_next_gap},
            {"a_row_out_of_order_stops_every_later_gap", t_a_row_out_of_order_stops_every_later_gap},
            {"an_empty_listing_sweeps_only_with_empty_ok", t_an_empty_listing_sweeps_only_with_empty_ok},
            {"a_full_page_whose_last_row_has_a_bad_id_is_a_bad_answer",
             t_a_full_page_whose_last_row_has_a_bad_id_is_a_bad_answer},
            {"truncated_json_after_two_rows_keeps_their_puts_and_no_final_gap",
             t_truncated_json_after_two_rows_keeps_their_puts_and_no_final_gap})
