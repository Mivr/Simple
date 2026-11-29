#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, BRANDS = 2, RULES = 19 };

static const char id_text[] = "11111111-2222-4333-8444-000000000077";
static const char id_json[] = "\"11111111-2222-4333-8444-000000000077\"";

static bool ready(void) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    d1fx_forget_commands();
    return true;
}

static club_net_outcome_t parse_one(const d1fx_row_t *row, d1_done_page_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_arg_page_t arg;
    club_net_wanted_t wanted;
    club_net_outcome_t outcome;
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    wanted = d1fx_wanted(D1_OP_EVENTS, &arg, sizeof arg);
    outcome = d1fx_parse(&wanted, HTTP_OK, d1fx_answer(row, 1), raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static const cal_event_core_t *put_core(void) {
    for (size_t pos = 0; pos < d1fx_n_commands(); pos++) {
        if (d1fx_command_at(pos)->h.type == CAL_PUT_EVENT) return (const cal_event_core_t *)d1fx_command_at(pos)->p.b;
    }
    return NULL;
}

static const cal_event_text_t *put_text(uint16_t type) {
    for (size_t pos = 0; pos < d1fx_n_commands(); pos++) {
        if (d1fx_command_at(pos)->h.type == type) return (const cal_event_text_t *)d1fx_command_at(pos)->p.b;
    }
    return NULL;
}

static const char *const rule_column_names[RULES] = {"missing id", "upper-case id", "short id", "bad start",
                                                      "bad end",    "end before start", "unknown brand",
                                                      "brand number", "unknown status", "name number",
                                                      "name with nul", "bad series", "extra number",
                                                      "repeated id", "nested sold out", "nested kind",
                                                      "missing name", "lower-case t", "brand upper case"};

static d1fx_row_t broken_row(size_t rule) {
    d1fx_row_t row = d1fx_event_row(id_json);
    const size_t column[RULES] = {D1FX_COL_ID,     D1FX_COL_ID,       D1FX_COL_ID,       D1FX_COL_STARTS,
                                  D1FX_COL_ENDS,   D1FX_COL_ENDS,     D1FX_COL_BRAND,    D1FX_COL_BRAND,
                                  D1FX_COL_STATUS, D1FX_COL_NAME,     D1FX_COL_NAME,     D1FX_COL_SERIES,
                                  D1FX_COL_EXTRA,  D1FX_COLS, D1FX_COL_SOLD_OUT, D1FX_COL_KIND,
                                  D1FX_COL_NAME,   D1FX_COL_STARTS,   D1FX_COL_BRAND};
    const char *value[RULES] = {NULL,
                                "\"11111111-2222-4333-8444-00000000007A\"",
                                "\"11111111-2222-4333-8444-0000000000\"",
                                "\"2026-12-05T20:00:00+02:00\"",
                                "1796522400",
                                "\"2026-12-05T19:59:59Z\"",
                                "\"00000000-0000-4000-8000-000000000000\"",
                                "1",
                                "\"live\"",
                                "42",
                                "\"Зимна\\u0000нощ\"",
                                "\"series-1\"",
                                "3",
                                "\"11111111-2222-4333-8444-000000000077\"",
                                "{\"value\":1}",
                                "[\"party\"]",
                                NULL,
                                "\"2026-12-05t20:00:00Z\"",
                                "\"6A7B8C9D-0E1F-4A2B-8C3D-4E5F6A7B8C9D\""};
    if (column[rule] == D1FX_COLS) {
        row.tail = ",\"id\":\"11111111-2222-4333-8444-000000000077\"";
    } else {
        row.value[column[rule]] = value[rule];
    }
    return row;
}

static void t_every_broken_rule_skips_the_row_and_counts_it(ctest_t *t) {
    for (size_t rule = 0; rule < RULES; rule++) {
        d1fx_row_t row = broken_row(rule);
        d1_done_page_t done;
        CHECK(t, ready());
        CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
        CHECK_EQ_U64(t, d1fx_n_commands(), BRANDS);
        CHECK_EQ_U64(t, done.rows, 1);
        CHECK_EQ_U64(t, done.skipped, 1);
        CHECK_EQ_U64(t, done.verdict, D1_DONE_EMPTY_REFUSED);
        if (d1fx_n_commands() != BRANDS) CHECK_EQ_STR(t, rule_column_names[rule], "");
    }
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_values_outside_the_lists_read_as_zero(ctest_t *t) {
    d1fx_row_t row = d1fx_event_row(id_json);
    d1_done_page_t done;
    row.value[D1FX_COL_KIND] = "\"concert\"";
    row.value[D1FX_COL_SOLD_OUT] = "\"1\"";
    row.value[D1FX_COL_STATUS] = "\"hidden\"";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, put_core() != NULL);
    CHECK_EQ_U64(t, put_core()->kind, 0);
    CHECK_EQ_U64(t, put_core()->flags, 0);
    CHECK_EQ_U64(t, put_core()->status, 4);
    row.value[D1FX_COL_KIND] = "\"education\"";
    row.value[D1FX_COL_SOLD_OUT] = "true";
    row.value[D1FX_COL_STATUS] = "\"cancelled\"";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, put_core()->kind, 3);
    CHECK_EQ_U64(t, put_core()->flags, 1);
    CHECK_EQ_U64(t, put_core()->status, 3);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_extra_brands_set_the_bits_of_configured_brands_only(ctest_t *t) {
    d1fx_row_t row = d1fx_event_row(id_json);
    d1_done_page_t done;
    row.value[D1FX_COL_EXTRA] = "\"99999999-0000-4000-8000-000000000000,7b8c9d0e-1f2a-4b3c-9d4e-5f6a7b8c9d0e,x\"";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, put_core() != NULL);
    CHECK_EQ_U64(t, put_core()->brand, 1);
    CHECK_EQ_U64(t, put_core()->extra_brands, 2);
    CHECK_EQ_U64(t, done.skipped, 0);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_series_and_an_empty_series_are_put(ctest_t *t) {
    d1fx_row_t row = d1fx_event_row(id_json);
    d1_done_page_t done;
    cal_event_series_t want;
    memset(&want, 0, sizeof want);
    d1fx_id(id_text, want.id);
    d1fx_id("33333333-0000-4000-8000-000000000003", want.series);
    row.value[D1FX_COL_SERIES] = "\"33333333-0000-4000-8000-000000000003\"";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, d1fx_command_is(BRANDS + 3, CAL_PUT_EVENT_SERIES, &want, sizeof want));
    memset(want.series, 0, sizeof want.series);
    row.value[D1FX_COL_SERIES] = "\"\"";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, d1fx_command_is(BRANDS + 3, CAL_PUT_EVENT_SERIES, &want, sizeof want));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_long_name_is_trimmed_and_cut_on_a_character_boundary(ctest_t *t) {
    d1fx_row_t row = d1fx_event_row(id_json);
    d1_done_page_t done;
    const char *name = d1fx_repeat("Я", 40);
    static char quoted[128];
    memset(quoted, 0, sizeof quoted);
    memcpy(quoted, "\"  ", 3);
    memcpy(quoted + 3, name, 80);
    memcpy(quoted + 83, " \"", 2);
    row.value[D1FX_COL_NAME] = quoted;
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, put_text(CAL_PUT_NAME) != NULL);
    CHECK_EQ_MEM(t, put_text(CAL_PUT_NAME)->text, CAL_TEXT, name, CAL_TEXT);
    CHECK_EQ_MEM(t, put_text(CAL_PUT_SLUG)->text, 7, "-12-05\0", 7);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_null_name_is_an_empty_name(ctest_t *t) {
    d1fx_row_t row = d1fx_event_row(id_json);
    d1_done_page_t done;
    char zero[CAL_TEXT];
    memset(zero, 0, sizeof zero);
    row.value[D1FX_COL_NAME] = "null";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, put_text(CAL_PUT_NAME) != NULL);
    CHECK_EQ_MEM(t, put_text(CAL_PUT_NAME)->text, CAL_TEXT, zero, CAL_TEXT);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_times_with_a_fraction_or_z_and_a_summer_slug_date(ctest_t *t) {
    d1fx_row_t row = d1fx_event_row(id_json);
    d1_done_page_t done;
    row.value[D1FX_COL_STARTS] = "\"2026-07-15T21:30:00.750Z\"";
    row.value[D1FX_COL_ENDS] = "\"2026-07-16T03:00:00Z\"";
    row.value[D1FX_COL_NAME] = "\"Late Show\"";
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_one(&row, &done), CLUB_NET_OK);
    CHECK(t, put_core() != NULL);
    CHECK_EQ_I64(t, put_core()->start_utc, 1784151000);
    CHECK_EQ_I64(t, put_core()->end_utc, 1784170800);
    CHECK_EQ_STR(t, put_text(CAL_PUT_SLUG)->text, "late-show-07-16");
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_event_rows",
            {"every_broken_rule_skips_the_row_and_counts_it", t_every_broken_rule_skips_the_row_and_counts_it},
            {"values_outside_the_lists_read_as_zero", t_values_outside_the_lists_read_as_zero},
            {"extra_brands_set_the_bits_of_configured_brands_only",
             t_extra_brands_set_the_bits_of_configured_brands_only},
            {"a_series_and_an_empty_series_are_put", t_a_series_and_an_empty_series_are_put},
            {"a_long_name_is_trimmed_and_cut_on_a_character_boundary",
             t_a_long_name_is_trimmed_and_cut_on_a_character_boundary},
            {"a_null_name_is_an_empty_name", t_a_null_name_is_an_empty_name},
            {"times_with_a_fraction_or_z_and_a_summer_slug_date", t_times_with_a_fraction_or_z_and_a_summer_slug_date})
