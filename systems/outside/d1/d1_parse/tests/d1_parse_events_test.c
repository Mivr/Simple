#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { BRANDS = 2, PER_ROW = 5, EVENT_START = 1800127800, EVENT_END = 1800149400 };

static const char prefix[] = "e1e1e1e1-2222-4333-8444-00000000";
static const char evening[] = "Северна вечер / North Evening";
static const char evening_slug[] = "-north-evening-01-16";

static d1_arg_page page_arg(uint16_t page, uint8_t flags) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = flags;
    return arg;
}

static uint8_t parse_events(const d1_arg_page *arg, core_str_t body, d1_done_page *done) {
    uint8_t raw[D1_DONE_BYTES];
    uint8_t outcome;
    memset(raw, 0, sizeof raw);
    outcome = bench_call_done(D1_OP_EVENTS, arg, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static fx_row evening_row(size_t number) { return fx_event_row(fx_quoted(fx_numbered_id(prefix, number))); }

static calendar_put_event evening_core(size_t number) {
    calendar_put_event core;
    memset(&core, 0, sizeof core);
    fx_id(fx_numbered_id(prefix, number), core.event_id);
    core.start_utc = EVENT_START;
    core.end_utc = EVENT_END;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return core;
}

static calendar_put_name text_of(size_t number, const char *text) {
    calendar_put_name name;
    memset(&name, 0, sizeof name);
    fx_id(fx_numbered_id(prefix, number), name.event_id);
    name.text_bytes = (uint16_t)strlen(text);
    return name;
}

static calendar_drop_event_gap gap_of(const char *after, const char *before, uint8_t bounds) {
    calendar_drop_event_gap gap;
    memset(&gap, 0, sizeof gap);
    if (after != NULL) fx_id(after, gap.after);
    if (before != NULL) fx_id(before, gap.before);
    gap.bounds = bounds;
    return gap;
}

static bool row_records_at(uint32_t place, size_t number, const char *after) {
    calendar_put_event core = evening_core(number);
    calendar_put_name name = text_of(number, evening), slug = text_of(number, evening_slug);
    calendar_drop_event_gap gap = gap_of(after, fx_numbered_id(prefix, number), after == NULL ? CALENDAR_GAP_FROM_LOWEST : 0);
    calendar_put_event_series series;
    memset(&series, 0, sizeof series);
    memcpy(series.event_id, core.event_id, sizeof series.event_id);
    return d1_parse_bench_is(place, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, sizeof core, &core, fx_text("")}) &&
           d1_parse_bench_is(place + 1, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_NAME, sizeof name, &name, fx_text(evening)}) &&
           d1_parse_bench_is(place + 2, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG, sizeof slug, &slug, fx_text(evening_slug)}) &&
           d1_parse_bench_is(place + 3, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, sizeof series, &series, fx_text("")}) &&
           d1_parse_bench_is(place + 4, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, sizeof gap, &gap, fx_text("")});
}

static bool brand_at(uint32_t place, uint8_t number, const char *name, const char *url) {
    calendar_put_brand brand;
    char tail[D1_PARSE_BRAND_NAME_MAX + D1_PARSE_BRAND_URL_MAX + 1];
    memset(&brand, 0, sizeof brand);
    brand.brand = number;
    brand.name_bytes = (uint8_t)strlen(name);
    brand.url_bytes = (uint8_t)strlen(url);
    memcpy(tail, name, brand.name_bytes);
    memcpy(tail + brand.name_bytes, url, brand.url_bytes + 1u);
    return d1_parse_bench_is(place, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND, sizeof brand, &brand, fx_text(tail)});
}

static void t_page_zero_puts_brands_then_five_records_per_row_and_a_final_gap(ctest_t *test) {
    static fx_row rows[1];
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    static d1_done_page done;
    static calendar_drop_event_gap last;
    CHECK(test, d1_parse_bench_open());
    last = gap_of(fx_numbered_id(prefix, 7), NULL, CALENDAR_GAP_TO_HIGHEST);
    rows[0] = evening_row(7);
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), BRANDS + PER_ROW + 1 + 1);
    CHECK(test, brand_at(0, 1, "Lantern Hall", "https://lantern.example/nights"));
    CHECK(test, brand_at(1, 2, "Кафе Пример", "https://cafe.example/program"));
    CHECK(test, row_records_at(BRANDS, 7, NULL));
    CHECK(test, d1_parse_bench_is(BRANDS + PER_ROW, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, sizeof last, &last, fx_text("")}));
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(test, done.rows, 1);
    CHECK_EQ_U64(test, done.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
}

static d1_brand_row folded_brand(void) {
    static const char name[] = "Example Club";
    static const char url[] = "https://club.example/events";
    d1_brand_row row;
    memset(&row, 0, sizeof row);
    fx_id(fx_brand_one, row.outside);
    row.brand = 5;
    row.name_bytes = (uint8_t)(sizeof name - 1u);
    row.url_bytes = (uint8_t)(sizeof url - 1u);
    memcpy(row.name, name, sizeof name - 1u);
    memcpy(row.url, url, sizeof url - 1u);
    return row;
}

static evtest_rc fold_brands(uint8_t count, const d1_brand_row *rows, uint8_t records) {
    static _Alignas(8) unsigned char record[sizeof(d1_brands_set) + D1_BRANDS_TAIL_MAX];
    d1_brands_set fixed = {.count = count};
    memset(record, 0, sizeof record);
    memcpy(record, &fixed, sizeof fixed);
    if (records > 0) memcpy(record + sizeof fixed, rows, sizeof *rows * records);
    return d1_parse_bench_fold(D1_BRANDS_SET, record, (uint32_t)(sizeof fixed + sizeof *rows * records), true);
}

static void t_a_folded_brands_set_names_the_brand_of_each_event(ctest_t *test) {
    static fx_row rows[1];
    static d1_brand_row brand;
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    static d1_done_page done;
    calendar_put_event core = evening_core(7);
    brand = folded_brand();
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, fold_brands(1, &brand, 1), EVTEST_OK);
    rows[0] = evening_row(7);
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND), 1);
    CHECK(test, brand_at(0, 5, "Example Club", "https://club.example/events"));
    core.brand = 5;
    CHECK(test, d1_parse_bench_is(1, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, sizeof core, &core, fx_text("")}));
}

static void t_an_empty_brands_set_skips_the_events_of_an_unknown_brand(ctest_t *test) {
    static fx_row rows[1];
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    static d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, fold_brands(0, NULL, 0), EVTEST_OK);
    rows[0] = evening_row(7);
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND), 0);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 0);
}

static void t_a_later_page_puts_no_brands(ctest_t *test) {
    fx_row rows[1];
    d1_arg_page arg = page_arg(1, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    fx_id(fx_numbered_id(prefix, 3), arg.after_row);
    fx_id(fx_numbered_id(prefix, 2), arg.after_issued);
    rows[0] = evening_row(7);
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_BRAND), 0);
    CHECK(test, row_records_at(0, 7, fx_numbered_id(prefix, 2)));
    CHECK_EQ_U64(test, bench_total(), PER_ROW + 1 + 1);
}

static core_str_t full_page(size_t first) {
    static fx_row rows[D1_PARSE_EVENTS_PAGE];
    for (size_t place = 0; place < D1_PARSE_EVENTS_PAGE; place++) rows[place] = evening_row(first + place);
    return fx_answer(rows, D1_PARSE_EVENTS_PAGE);
}

static uint8_t first_full_page(d1_done_page *done) {
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    return parse_events(&arg, full_page(100), done);
}

static uint8_t page_after(d1_done_page *done) {
    fx_row rows[1];
    d1_arg_page arg = page_arg(1, done->flags);
    memcpy(arg.after_row, done->last_row, sizeof arg.after_row);
    memcpy(arg.after_issued, done->last_issued, sizeof arg.after_issued);
    rows[0] = evening_row(200);
    return parse_events(&arg, fx_answer(rows, 1), done);
}

static void t_gaps_continue_across_two_pages_from_the_last_issued_id(ctest_t *test) {
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, first_full_page(&done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.rows, D1_PARSE_EVENTS_PAGE);
    CHECK_EQ_U64(test, bench_total(), BRANDS + PER_ROW * D1_PARSE_EVENTS_PAGE + 1);
    CHECK(test, row_records_at(BRANDS + PER_ROW, 101, fx_numbered_id(prefix, 100)));
    CHECK_EQ_U64(test, page_after(&done), OUTCALL_OUTCOME_OK);
    CHECK(test, row_records_at(0, 200, fx_numbered_id(prefix, 149)));
}

static void t_a_skipped_row_is_swept_by_the_next_gap(ctest_t *test) {
    static fx_row rows[3];
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    rows[0] = evening_row(1);
    rows[1] = evening_row(2);
    rows[1].value[FX_COL_STATUS] = "\"live\"";
    rows[2] = evening_row(3);
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, 3), &done), OUTCALL_OUTCOME_OK);
    CHECK(test, row_records_at(BRANDS, 1, NULL));
    CHECK(test, row_records_at(BRANDS + PER_ROW, 3, fx_numbered_id(prefix, 1)));
    CHECK_EQ_U64(test, done.rows, 3);
    CHECK_EQ_U64(test, done.skipped, 1);
}

static void t_a_row_out_of_order_stops_every_later_gap(ctest_t *test) {
    static fx_row rows[3];
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    rows[0] = evening_row(1);
    rows[1] = evening_row(5);
    rows[2] = evening_row(3);
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, 3), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), BRANDS + PER_ROW + PER_ROW + PER_ROW - 1 + 1);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP), 2);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT), 3);
    CHECK_EQ_U64(test, done.flags, D1_PAGE_ISSUED_ANY);
}

static void t_an_empty_listing_sweeps_only_with_empty_ok(ctest_t *test) {
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK);
    d1_done_page done;
    calendar_drop_event_gap all = gap_of(NULL, NULL, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST);
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(NULL, 0), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), BRANDS + 1 + 1);
    CHECK(test, d1_parse_bench_is(BRANDS, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_EVENT_GAP, sizeof all, &all, fx_text("")}));
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
    arg.flags = D1_PAGE_GAPS_OK;
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(NULL, 0), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), BRANDS + 1);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_EMPTY_REFUSED);
}

static void t_a_full_page_whose_last_row_has_a_bad_id_is_a_bad_answer(ctest_t *test) {
    static fx_row rows[D1_PARSE_EVENTS_PAGE];
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < D1_PARSE_EVENTS_PAGE; place++) rows[place] = evening_row(place);
    rows[D1_PARSE_EVENTS_PAGE - 1].value[FX_COL_ID] = "\"not-an-id\"";
    CHECK_EQ_U64(test, parse_events(&arg, fx_answer(rows, D1_PARSE_EVENTS_PAGE), &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_NONE);
}

static void t_truncated_json_after_two_rows_keeps_their_puts_and_no_final_gap(ctest_t *test) {
    static fx_row rows[2];
    d1_arg_page arg = page_arg(0, D1_PAGE_GAPS_OK);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    rows[0] = evening_row(1);
    rows[1] = evening_row(2);
    fx_doc_start();
    fx_open_rows();
    fx_put_row(&rows[0]);
    fx_put_row(&rows[1]);
    d1_parse_fx_put(",{\"id\":\"e1e1e1e1-2222");
    CHECK_EQ_U64(test, parse_events(&arg, d1_parse_fx_doc(), &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_total(), BRANDS + 2 * PER_ROW + 1);
    CHECK(test, row_records_at(BRANDS + PER_ROW, 2, fx_numbered_id(prefix, 1)));
}

CTEST_SUITE("d1_parse_events",
            {"a_folded_brands_set_names_the_brand_of_each_event", t_a_folded_brands_set_names_the_brand_of_each_event},
            {"an_empty_brands_set_skips_the_events_of_an_unknown_brand",
             t_an_empty_brands_set_skips_the_events_of_an_unknown_brand},
            {"page_zero_puts_brands_then_five_records_per_row_and_a_final_gap",
             t_page_zero_puts_brands_then_five_records_per_row_and_a_final_gap},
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
