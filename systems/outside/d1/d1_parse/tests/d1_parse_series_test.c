#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_direct.h"

enum { RULES = 8, SLICES_OF_A_FULL_PAGE = 4, WAKES_OF_A_FULL_PAGE = SLICES_OF_A_FULL_PAGE - 1 };

static const char prefix[] = "3a3a3a3a-0000-4000-8000-00000000";

static fx_row rows[D1_PARSE_SERIES_PAGE];

static uint8_t parse_series(uint8_t flags, core_str_t body, d1_done_page *done) {
    uint8_t raw[D1_DONE_BYTES];
    d1_arg_page arg;
    uint8_t outcome;
    memset(&arg, 0, sizeof arg);
    memset(raw, 0, sizeof raw);
    arg.flags = flags;
    outcome = bench_call_done(D1_OP_SERIES, &arg, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static fx_row series_row(size_t number, const char *name_json) {
    return fx_series_row(fx_quoted(fx_numbered_id(prefix, number)), name_json);
}

static calendar_put_series series_of(size_t number, const char *name) {
    calendar_put_series series;
    memset(&series, 0, sizeof series);
    fx_id(fx_numbered_id(prefix, number), series.series_id);
    series.name_bytes = (uint16_t)strlen(name);
    return series;
}

static calendar_drop_event_gap gap_of(const char *after, const char *before, uint8_t bounds) {
    calendar_drop_event_gap gap;
    memset(&gap, 0, sizeof gap);
    if (after != NULL) fx_id(after, gap.after);
    if (before != NULL) fx_id(before, gap.before);
    gap.bounds = bounds;
    return gap;
}

static void t_each_series_row_puts_the_series_and_a_gap_then_a_final_gap(ctest_t *test) {
    static d1_done_page done;
    static calendar_put_series first, second;
    static calendar_drop_event_gap below, between, above;
    CHECK(test, d1_parse_bench_open());
    first = series_of(1, "Съботни срещи");
    second = series_of(2, "Quiet Mondays");
    below = gap_of(NULL, fx_numbered_id(prefix, 1), CALENDAR_GAP_FROM_LOWEST);
    between = gap_of(fx_numbered_id(prefix, 1), fx_numbered_id(prefix, 2), 0);
    above = gap_of(fx_numbered_id(prefix, 2), NULL, CALENDAR_GAP_TO_HIGHEST);
    rows[0] = series_row(1, "\"Съботни срещи\"");
    rows[1] = series_row(2, "\" Quiet Mondays\\t\"");
    CHECK_EQ_U64(test, parse_series(D1_PAGE_GAPS_OK, fx_answer(rows, 2), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 5 + 1);
    CHECK(test, d1_parse_bench_is(0, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, sizeof first, &first, fx_text("Съботни срещи")}));
    CHECK(test, d1_parse_bench_is(1, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, sizeof below, &below, fx_text("")}));
    CHECK(test, d1_parse_bench_is(2, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, sizeof second, &second, fx_text("Quiet Mondays")}));
    CHECK(test, d1_parse_bench_is(3, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, sizeof between, &between, fx_text("")}));
    CHECK(test, d1_parse_bench_is(4, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, sizeof above, &above, fx_text("")}));
}

static void t_every_broken_series_rule_skips_the_row(ctest_t *test) {
    const char *ids[RULES] = {"\"00000000-0000-0000-0000-000000000000\"", "\"3a3a3a3a-0000-4000-8000-00000000000A\"",
                              "7", NULL, "\"3a3a3a3a-0000-4000-8000-000000000001\"",
                              "\"3a3a3a3a-0000-4000-8000-000000000001\"", "\"3a3a3a3a-0000-4000-8000-000000000001\"",
                              "\"3a3a3a3a-0000-4000-8000-000000000001\""};
    const char *names[RULES] = {"\"A\"", "\"A\"", "\"A\"", "\"A\"", "12", "\"A\\u0000B\"", "{\"bg\":\"A\"}", NULL};
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    for (size_t rule = 0; rule < RULES; rule++) {
        rows[0] = fx_series_row(ids[rule], names[rule]);
        CHECK_EQ_U64(test, parse_series(D1_PAGE_GAPS_OK, fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
        CHECK_EQ_U64(test, bench_total(), 1);
        CHECK_EQ_U64(test, done.skipped, 1);
        CHECK_EQ_U64(test, done.verdict, D1_DONE_EMPTY_REFUSED);
    }
    rows[0] = series_row(1, "\"A\"");
    rows[0].tail = ",\"name\":\"B\"";
    CHECK_EQ_U64(test, parse_series(D1_PAGE_GAPS_OK, fx_answer(rows, 1), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.skipped, 1);
}

static void t_a_full_page_walks_from_its_blob_without_a_final_gap(ctest_t *test) {
    d1_done_page done;
    d1_arg_page arg;
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_parse_bench_open());
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    for (size_t place = 0; place < D1_PARSE_SERIES_PAGE; place++) rows[place] = series_row(place + 1, "\"Серия\"");
    fx_id(fx_numbered_id(prefix, D1_PARSE_SERIES_PAGE), last);
    CHECK(test, d1_parse_direct_open());
    CHECK_EQ_U64(test, direct_walk_call(D1_OP_SERIES, &arg, fx_answer(rows, D1_PARSE_SERIES_PAGE), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_PARSE_NEXT), SLICES_OF_A_FULL_PAGE - 1);
    CHECK_EQ_U64(test, done.rows, D1_PARSE_SERIES_PAGE);
    CHECK_EQ_U64(test, d1_parse_direct_count(D1_CLOCK_WAKE), WAKES_OF_A_FULL_PAGE);
    CHECK_EQ_U64(test, d1_parse_direct_total(), 2 * D1_PARSE_SERIES_PAGE + 2 * SLICES_OF_A_FULL_PAGE - 1 + WAKES_OF_A_FULL_PAGE);
    CHECK_EQ_MEM(test, done.last_row, D1_ID_BYTES, last, D1_ID_BYTES);
    CHECK_EQ_MEM(test, done.last_issued, D1_ID_BYTES, last, D1_ID_BYTES);
    CHECK_EQ_U64(test, done.flags, D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY);
}

static void t_a_full_page_inline_is_a_bad_answer(ctest_t *test) {
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < D1_PARSE_SERIES_PAGE; place++) rows[place] = series_row(place + 1, "\"Серия\"");
    CHECK_EQ_U64(test, parse_series(D1_PAGE_GAPS_OK, fx_answer(rows, D1_PARSE_SERIES_PAGE), &done),
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_count(D1_PARSE_NEXT), 0);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES), D1_PARSE_SLICE_ROWS);
}

static void t_an_empty_series_listing_sweeps_only_with_empty_ok(ctest_t *test) {
    d1_done_page done;
    calendar_drop_event_gap all = gap_of(NULL, NULL, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST);
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, parse_series(D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK, fx_answer(NULL, 0), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 1 + 1);
    CHECK(test, d1_parse_bench_is(0, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, sizeof all, &all, fx_text("")}));
    CHECK_EQ_U64(test, parse_series(0, fx_answer(NULL, 0), &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 1);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
}

CTEST_SUITE("d1_parse_series",
            {"each_series_row_puts_the_series_and_a_gap_then_a_final_gap",
             t_each_series_row_puts_the_series_and_a_gap_then_a_final_gap},
            {"every_broken_series_rule_skips_the_row", t_every_broken_series_rule_skips_the_row},
            {"a_full_page_walks_from_its_blob_without_a_final_gap",
             t_a_full_page_walks_from_its_blob_without_a_final_gap},
            {"a_full_page_inline_is_a_bad_answer", t_a_full_page_inline_is_a_bad_answer},
            {"an_empty_series_listing_sweeps_only_with_empty_ok", t_an_empty_series_listing_sweeps_only_with_empty_ok})
