#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { BRANDS = 2, RULES = 19, NAME_CUT = 56 };

static const char id_text[] = "e1e1e1e1-2222-4333-8444-000000000077";
static const char id_json[] = "\"e1e1e1e1-2222-4333-8444-000000000077\"";

static uint8_t parse_one(const fx_row *row, d1_done_page *done) {
    uint8_t raw[D1_DONE_BYTES];
    d1_arg_page arg;
    uint8_t outcome;
    memset(&arg, 0, sizeof arg);
    memset(raw, 0, sizeof raw);
    arg.flags = D1_PAGE_GAPS_OK;
    outcome = bench_call_done(D1_OP_EVENTS, &arg, fx_answer(row, 1), raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static calendar_put_event put_core(void) {
    calendar_put_event core;
    const unsigned char *record = d1_parse_bench_record(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, 0, NULL, NULL);
    memset(&core, 0xEE, sizeof core);
    if (record != NULL) memcpy(&core, record, sizeof core);
    return core;
}

static core_str_t put_text(uint16_t kind) {
    uint32_t length = 0;
    const unsigned char *record = d1_parse_bench_record(kind, 0, &length, NULL);
    if (record == NULL || length < sizeof(calendar_put_name)) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)record + sizeof(calendar_put_name), length - sizeof(calendar_put_name)};
}

static const size_t column[RULES] = {FX_COL_ID,     FX_COL_ID,   FX_COL_ID,    FX_COL_STARTS,   FX_COL_ENDS,
                              FX_COL_ENDS,   FX_COL_BRAND, FX_COL_BRAND, FX_COL_STATUS,  FX_COL_NAME,
                              FX_COL_NAME,   FX_COL_SERIES, FX_COL_EXTRA, FX_COLS,        FX_COL_SOLD_OUT,
                              FX_COL_KIND,   FX_COL_NAME,  FX_COL_STARTS, FX_COL_BRAND};
static const char *const value[RULES] = {NULL,
                            "\"e1e1e1e1-2222-4333-8444-00000000007A\"",
                            "\"e1e1e1e1-2222-4333-8444-0000000000\"",
                            "\"2027-01-16T19:30:00+02:00\"",
                            "1800149400",
                            "\"2027-01-16T19:29:59Z\"",
                            "\"00000000-0000-4000-8000-000000000000\"",
                            "1",
                            "\"live\"",
                            "42",
                            "\"Северна\\u0000вечер\"",
                            "\"series-1\"",
                            "3",
                            "\"e1e1e1e1-2222-4333-8444-000000000077\"",
                            "{\"value\":1}",
                            "[\"party\"]",
                            NULL,
                            "\"2027-01-16t19:30:00Z\"",
                            "\"5C1D2E3F-4A5B-4C6D-8E7F-90A1B2C3D4E5\""};

static fx_row broken_row(size_t rule) {
    fx_row row = fx_event_row(id_json);
    if (column[rule] == FX_COLS) {
        row.tail = ",\"id\":\"e1e1e1e1-2222-4333-8444-000000000077\"";
    } else {
        row.value[column[rule]] = value[rule];
    }
    return row;
}

static void t_every_broken_rule_skips_the_row_and_counts_it(ctest_t *test) {
    CHECK(test, d1_parse_bench_open());
    for (size_t rule = 0; rule < RULES; rule++) {
        fx_row row = broken_row(rule);
        d1_done_page done;
        CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
        CHECK_EQ_U64(test, bench_total(), BRANDS + 1);
        CHECK_EQ_U64(test, done.rows, 1);
        CHECK_EQ_U64(test, done.skipped, 1);
        CHECK_EQ_U64(test, done.verdict, D1_DONE_EMPTY_REFUSED);
        if (bench_total() != BRANDS + 1) CHECK_EQ_U64(test, rule, RULES);
    }
}

static void t_values_outside_the_lists_read_as_zero(ctest_t *test) {
    fx_row row = fx_event_row(id_json);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    row.value[FX_COL_KIND] = "\"concert\"";
    row.value[FX_COL_SOLD_OUT] = "\"1\"";
    row.value[FX_COL_STATUS] = "\"hidden\"";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, put_core().kind, 0);
    CHECK_EQ_U64(test, put_core().flags, 0);
    CHECK_EQ_U64(test, put_core().status, 4);
    row.value[FX_COL_KIND] = "\"education\"";
    row.value[FX_COL_SOLD_OUT] = "true";
    row.value[FX_COL_STATUS] = "\"cancelled\"";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, put_core().kind, 3);
    CHECK_EQ_U64(test, put_core().flags, 1);
    CHECK_EQ_U64(test, put_core().status, 3);
}

static void t_extra_brands_set_the_bits_of_configured_brands_only(ctest_t *test) {
    fx_row row = fx_event_row(id_json);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    row.value[FX_COL_EXTRA] = "\"99999999-0000-4000-8000-000000000000,6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6,x\"";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, put_core().brand, 1);
    CHECK_EQ_U64(test, put_core().extra_brands, 2);
    CHECK_EQ_U64(test, done.skipped, 0);
}

static void t_a_series_and_an_empty_series_are_put(ctest_t *test) {
    fx_row row = fx_event_row(id_json);
    d1_done_page done;
    calendar_put_event_series want;
    CHECK(test, d1_parse_bench_open());
    memset(&want, 0, sizeof want);
    fx_id(id_text, want.event_id);
    fx_id("3a3a3a3a-0000-4000-8000-000000000003", want.series_id);
    row.value[FX_COL_SERIES] = "\"3a3a3a3a-0000-4000-8000-000000000003\"";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK(test, d1_parse_bench_is(BRANDS + 3, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, sizeof want, &want, fx_text("")}));
    memset(want.series_id, 0, sizeof want.series_id);
    row.value[FX_COL_SERIES] = "\"\"";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK(test, d1_parse_bench_is(BRANDS + 3, &(bench_expect){OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT_SERIES, sizeof want, &want, fx_text("")}));
}

static void t_a_long_name_is_trimmed_and_cut_on_a_character_boundary(ctest_t *test) {
    fx_row row = fx_event_row(id_json);
    d1_done_page done;
    const char *name;
    static char quoted[128];
    CHECK(test, d1_parse_bench_open());
    name = fx_repeat("Я", 40);
    memset(quoted, 0, sizeof quoted);
    memcpy(quoted, "\"  ", 3);
    memcpy(quoted + 3, name, 80);
    memcpy(quoted + 83, " \"", 2);
    row.value[FX_COL_NAME] = quoted;
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_MEM(test, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_NAME).ptr, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_NAME).len,
                 name, NAME_CUT);
    CHECK_EQ_MEM(test, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG).ptr, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG).len,
                 "-01-16", 6);
}

static void t_a_null_name_is_an_empty_name(ctest_t *test) {
    fx_row row = fx_event_row(id_json);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    row.value[FX_COL_NAME] = "null";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_NAME), 1);
    CHECK_EQ_U64(test, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_NAME).len, 0);
}

static void t_times_with_a_fraction_or_z_and_a_summer_slug_date(ctest_t *test) {
    fx_row row = fx_event_row(id_json);
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    row.value[FX_COL_STARTS] = "\"2026-07-15T21:30:00.750Z\"";
    row.value[FX_COL_ENDS] = "\"2026-07-16T03:00:00Z\"";
    row.value[FX_COL_NAME] = "\"Late Show\"";
    CHECK_EQ_U64(test, parse_one(&row, &done), OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, put_core().start_utc, 1784151000);
    CHECK_EQ_I64(test, put_core().end_utc, 1784170800);
    CHECK_EQ_MEM(test, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG).ptr, put_text(OUTSIDE_FOREIGN_CALENDAR_PUT_SLUG).len,
                 "late-show-07-16", 15);
}

CTEST_SUITE("d1_parse_event_rows",
            {"every_broken_rule_skips_the_row_and_counts_it", t_every_broken_rule_skips_the_row_and_counts_it},
            {"values_outside_the_lists_read_as_zero", t_values_outside_the_lists_read_as_zero},
            {"extra_brands_set_the_bits_of_configured_brands_only",
             t_extra_brands_set_the_bits_of_configured_brands_only},
            {"a_series_and_an_empty_series_are_put", t_a_series_and_an_empty_series_are_put},
            {"a_long_name_is_trimmed_and_cut_on_a_character_boundary",
             t_a_long_name_is_trimmed_and_cut_on_a_character_boundary},
            {"a_null_name_is_an_empty_name", t_a_null_name_is_an_empty_name},
            {"times_with_a_fraction_or_z_and_a_summer_slug_date", t_times_with_a_fraction_or_z_and_a_summer_slug_date})
