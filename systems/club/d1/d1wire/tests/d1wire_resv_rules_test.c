#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, RULES = 24 };

static const int64_t k_ms = 1796119500250;
static const char resv_a_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";
static const char resv_b_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\"";
static const char k_json[] = "\"2026-12-01T10:05:00.250\"";

static d1fx_row_t g_rows[4];

static bool ready(void) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    d1fx_forget_commands();
    return true;
}

static club_net_outcome_t parse_op(uint16_t operation, core_str_t body, uint8_t done[CLUB_NET_DONE_ARG_BYTES]) {
    uint8_t arg[CLUB_NET_ARG_BYTES];
    club_net_wanted_t wanted;
    memset(arg, 0, sizeof arg);
    wanted = d1fx_wanted(operation, arg, sizeof arg);
    return d1fx_parse(&wanted, HTTP_OK, body, done);
}

static const size_t rule_column[RULES] = {
    D1FX_COL_ID,      D1FX_COL_ID,      D1FX_COL_EVENT,   D1FX_COL_EVENT,   D1FX_COL_TBL,     D1FX_COL_TBL,
    D1FX_COL_TBL,     D1FX_COL_TBL,     D1FX_COL_PARTY,   D1FX_COL_PARTY,   D1FX_COL_PARTY,   D1FX_COL_PARTY,
    D1FX_COL_ARRIVAL, D1FX_COL_ARRIVAL, D1FX_COL_STATUS,  D1FX_COL_CREATED, D1FX_COL_CREATED, D1FX_COL_UPDATED,
    D1FX_COL_NAME,    D1FX_COL_PHONE,   D1FX_COL_NOTES,   D1FX_COL_EMAIL,   D1FX_COL_REASON,  D1FX_COL_LANG};

static const char *const rule_value[RULES] = {"\"00000000-0000-0000-0000-000000000000\"",
                                              "\"2B7E1516-28AE-4D2A-9F15-88094F3C4A01\"",
                                              "\"00000000-0000-0000-0000-000000000000\"",
                                              NULL,
                                              "\"\"",
                                              "\"B3-B3-B3-B3-B3-B3\"",
                                              "\"B\\u00003\"",
                                              "3",
                                              "0",
                                              "256",
                                              "\"4\"",
                                              "4.5",
                                              "\"9:30\"",
                                              "\"21:30:00\"",
                                              "\"pending\"",
                                              "\"1970-01-01T00:00:00.999Z\"",
                                              "\"2026-12-01 10:00:00Z\"",
                                              "null",
                                              "42",
                                              "\"+000\\u0000000\"",
                                              "{\"text\":\"x\"}",
                                              "[\"mila@example.com\"]",
                                              "true",
                                              "{\"code\":\"bg\"}"};

static void t_every_broken_reservation_rule_skips_the_row(ctest_t *t) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_done_page_t done;
    for (size_t rule = 0; rule < RULES; rule++) {
        CHECK(t, ready());
        g_rows[0] = d1fx_resv_row(resv_a_json);
        g_rows[0].value[rule_column[rule]] = rule_value[rule];
        CHECK_EQ_I64(t, parse_op(D1_OP_RESV_ALL, d1fx_answer(g_rows, 1), raw), CLUB_NET_OK);
        memcpy(&done, raw, sizeof done);
        CHECK_EQ_U64(t, d1fx_n_commands(), 0);
        CHECK_EQ_U64(t, done.skipped, 1);
        if (done.skipped != 1) CHECK_EQ_U64(t, rule, RULES);
    }
    CHECK(t, ready());
    g_rows[0] = d1fx_resv_row(resv_a_json);
    g_rows[0].tail = ",\"party\":5";
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_ALL, d1fx_answer(g_rows, 1), raw), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_changed_page_returns_the_key_and_id_of_its_last_row(ctest_t *t) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_done_changed_t done;
    uint8_t last[16];
    CHECK(t, ready());
    g_rows[0] = d1fx_changed_row(resv_a_json, "\"2026-12-01T10:00:00.000\"");
    g_rows[1] = d1fx_changed_row(resv_b_json, k_json);
    g_rows[1].value[D1FX_COL_PARTY] = "0";
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_CHANGED, d1fx_answer(g_rows, 2), raw), CLUB_NET_OK);
    memcpy(&done, raw, sizeof done);
    d1fx_id(d1fx_resv_b, last);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(t, done.rows, 2);
    CHECK_EQ_U64(t, done.skipped, 1);
    CHECK_EQ_I64(t, done.last_ms, k_ms);
    CHECK_EQ_MEM(t, done.last_id, 16, last, 16);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_changed_row_with_a_broken_key_or_id_breaks_the_page(ctest_t *t) {
    const char *keys[4] = {"\"2026-12-01T10:05:00.25\"", "\"2026-12-01T10:05:00.250Z\"", "null", NULL};
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    uint8_t zero[CLUB_NET_DONE_ARG_BYTES];
    memset(zero, 0, sizeof zero);
    for (size_t pos = 0; pos < 4; pos++) {
        CHECK(t, ready());
        g_rows[0] = d1fx_changed_row(resv_a_json, k_json);
        g_rows[1] = d1fx_changed_row(resv_b_json, keys[pos]);
        g_rows[2] = d1fx_changed_row(resv_b_json, k_json);
        CHECK_EQ_I64(t, parse_op(D1_OP_RESV_CHANGED, d1fx_answer(g_rows, 3), raw), CLUB_NET_BAD_ANSWER);
        CHECK_EQ_MEM(t, raw, sizeof raw, zero, sizeof zero);
        CHECK_EQ_U64(t, d1fx_resv()->n_records, 1);
    }
    CHECK(t, ready());
    g_rows[1] = d1fx_changed_row("\"2b7e1516\"", k_json);
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_CHANGED, d1fx_answer(g_rows, 2), raw), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_an_empty_changed_page_returns_no_key(ctest_t *t) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_done_changed_t done;
    CHECK(t, ready());
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_CHANGED, d1fx_answer(NULL, 0), raw), CLUB_NET_OK);
    memcpy(&done, raw, sizeof done);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(t, done.rows, 0);
    CHECK_EQ_I64(t, done.last_ms, 0);
    CHECK_EQ_U64(t, d1fx_n_commands(), 0);
}

static void t_a_row_with_whole_seconds_and_one_with_milliseconds_both_read(ctest_t *t) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    resv_view_t view;
    uint8_t ident[16];
    CHECK(t, ready());
    g_rows[0] = d1fx_changed_row(resv_a_json, k_json);
    g_rows[0].value[D1FX_COL_UPDATED] = "\"2026-12-01T10:05:00Z\"";
    g_rows[1] = d1fx_changed_row(resv_b_json, k_json);
    g_rows[1].value[D1FX_COL_CREATED] = "\"2026-12-01T10:00:00.999Z\"";
    CHECK_EQ_I64(t, parse_op(D1_OP_RESV_CHANGED, d1fx_answer(g_rows, 2), raw), CLUB_NET_OK);
    d1fx_id(d1fx_resv_a, ident);
    CHECK(t, resv_view(d1fx_resv(), ident, &view));
    CHECK_EQ_I64(t, view.core.updated_utc, 1796119500);
    d1fx_id(d1fx_resv_b, ident);
    CHECK(t, resv_view(d1fx_resv(), ident, &view));
    CHECK_EQ_I64(t, view.core.created_utc, 1796119200);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_resv_rules",
            {"every_broken_reservation_rule_skips_the_row", t_every_broken_reservation_rule_skips_the_row},
            {"a_changed_page_returns_the_key_and_id_of_its_last_row",
             t_a_changed_page_returns_the_key_and_id_of_its_last_row},
            {"a_changed_row_with_a_broken_key_or_id_breaks_the_page",
             t_a_changed_row_with_a_broken_key_or_id_breaks_the_page},
            {"an_empty_changed_page_returns_no_key", t_an_empty_changed_page_returns_no_key},
            {"a_row_with_whole_seconds_and_one_with_milliseconds_both_read",
             t_a_row_with_whole_seconds_and_one_with_milliseconds_both_read})
