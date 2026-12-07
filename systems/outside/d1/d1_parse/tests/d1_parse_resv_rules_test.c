#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { RULES = 24, KEYS = 4, CREATED_UTC = 1799917200, UPDATED_UTC = 1799917620 };

static const int64_t key_ms = 1799917620250;
static const char key_json[] = "\"2027-01-14T09:07:00.250\"";

static fx_row rows[4];

static uint8_t parse_op(uint16_t operation, core_str_t body, uint8_t done[D1_DONE_BYTES]) {
    uint8_t arg[D1_ARG_BYTES];
    memset(arg, 0, sizeof arg);
    memset(done, 0, D1_DONE_BYTES);
    return bench_call_done(operation, arg, body, done);
}

static const size_t rule_column[RULES] = {
    FX_COL_ID,      FX_COL_ID,      FX_COL_EVENT,   FX_COL_EVENT,  FX_COL_TBL,     FX_COL_TBL,
    FX_COL_TBL,     FX_COL_TBL,     FX_COL_PARTY,   FX_COL_PARTY,  FX_COL_PARTY,   FX_COL_PARTY,
    FX_COL_ARRIVAL, FX_COL_ARRIVAL, FX_COL_STATUS,  FX_COL_CREATED, FX_COL_CREATED, FX_COL_UPDATED,
    FX_COL_NAME,    FX_COL_PHONE,   FX_COL_NOTES,   FX_COL_EMAIL,  FX_COL_REASON,  FX_COL_LANG};

static const char *const rule_value[RULES] = {"\"00000000-0000-0000-0000-000000000000\"",
                                              "\"C0C1C2C3-D0D1-4E0E-9F0F-A0A1A2A3A401\"",
                                              "\"00000000-0000-0000-0000-000000000000\"",
                                              NULL,
                                              "\"\"",
                                              "\"K7-K7-K7-K7-K7-K7\"",
                                              "\"K\\u00007\"",
                                              "7",
                                              "0",
                                              "256",
                                              "\"3\"",
                                              "3.5",
                                              "\"9:15\"",
                                              "\"22:15:00\"",
                                              "\"pending\"",
                                              "\"1970-01-01T00:00:00.999Z\"",
                                              "\"2027-01-14 09:00:00Z\"",
                                              "null",
                                              "42",
                                              "\"+000\\u0000111\"",
                                              "{\"text\":\"x\"}",
                                              "[\"todor@guest.example\"]",
                                              "true",
                                              "{\"code\":\"en\"}"};

static void t_every_broken_reservation_rule_skips_the_row(ctest_t *test) {
    uint8_t raw[D1_DONE_BYTES];
    d1_done_page done;
    CHECK(test, d1_parse_bench_open());
    for (size_t rule = 0; rule < RULES; rule++) {
        rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
        rows[0].value[rule_column[rule]] = rule_value[rule];
        CHECK_EQ_U64(test, parse_op(D1_OP_RESV_ALL, fx_answer(rows, 1), raw), OUTCALL_OUTCOME_OK);
        memcpy(&done, raw, sizeof done);
        CHECK_EQ_U64(test, bench_total(), 1);
        CHECK_EQ_U64(test, done.skipped, 1);
        if (done.skipped != 1) CHECK_EQ_U64(test, rule, RULES);
    }
    rows[0] = fx_resv_row(fx_quoted(fx_resv_one));
    rows[0].tail = ",\"party\":5";
    CHECK_EQ_U64(test, parse_op(D1_OP_RESV_ALL, fx_answer(rows, 1), raw), OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static void t_a_changed_page_returns_the_key_and_id_of_its_last_row(ctest_t *test) {
    uint8_t raw[D1_DONE_BYTES];
    d1_done_changed done;
    uint8_t last[D1_ID_BYTES];
    CHECK(test, d1_parse_bench_open());
    rows[0] = fx_changed_row(fx_quoted(fx_resv_one), "\"2027-01-14T09:00:00.000\"");
    rows[1] = fx_changed_row(fx_quoted(fx_resv_two), key_json);
    rows[1].value[FX_COL_PARTY] = "0";
    CHECK_EQ_U64(test, parse_op(D1_OP_RESV_CHANGED, fx_answer(rows, 2), raw), OUTCALL_OUTCOME_OK);
    memcpy(&done, raw, sizeof done);
    fx_id(fx_resv_two, last);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(test, done.rows, 2);
    CHECK_EQ_U64(test, done.skipped, 1);
    CHECK_EQ_I64(test, done.last_ms, key_ms);
    CHECK_EQ_MEM(test, done.last_id, D1_ID_BYTES, last, D1_ID_BYTES);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 1);
}

static void t_a_changed_row_with_a_broken_key_or_id_breaks_the_page(ctest_t *test) {
    const char *keys[KEYS] = {"\"2027-01-14T09:07:00.25\"", "\"2027-01-14T09:07:00.250Z\"", "null", NULL};
    uint8_t raw[D1_DONE_BYTES];
    uint8_t zero[D1_DONE_BYTES];
    CHECK(test, d1_parse_bench_open());
    memset(zero, 0, sizeof zero);
    for (size_t place = 0; place < KEYS; place++) {
        rows[0] = fx_changed_row(fx_quoted(fx_resv_one), key_json);
        rows[1] = fx_changed_row(fx_quoted(fx_resv_two), keys[place]);
        rows[2] = fx_changed_row(fx_quoted(fx_resv_two), key_json);
        CHECK_EQ_U64(test, parse_op(D1_OP_RESV_CHANGED, fx_answer(rows, 3), raw), OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_MEM(test, raw, sizeof raw, zero, sizeof zero);
        CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 1);
    }
    rows[1] = fx_changed_row("\"c0c1c2c3\"", key_json);
    CHECK_EQ_U64(test, parse_op(D1_OP_RESV_CHANGED, fx_answer(rows, 2), raw), OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_an_empty_changed_page_returns_no_key(ctest_t *test) {
    uint8_t raw[D1_DONE_BYTES];
    d1_done_changed done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, parse_op(D1_OP_RESV_CHANGED, fx_answer(NULL, 0), raw), OUTCALL_OUTCOME_OK);
    memcpy(&done, raw, sizeof done);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(test, done.rows, 0);
    CHECK_EQ_I64(test, done.last_ms, 0);
    CHECK_EQ_U64(test, bench_total(), 1);
}

static reservations_core put_at(uint32_t nth) {
    reservations_core core;
    const unsigned char *record = d1_parse_bench_record(OUTSIDE_FOREIGN_RESERVATIONS_PUT, nth, NULL, NULL);
    memset(&core, 0xEE, sizeof core);
    if (record != NULL) memcpy(&core, record, sizeof core);
    return core;
}

static void t_a_row_with_whole_seconds_and_one_with_milliseconds_both_read(ctest_t *test) {
    uint8_t raw[D1_DONE_BYTES];
    CHECK(test, d1_parse_bench_open());
    rows[0] = fx_changed_row(fx_quoted(fx_resv_one), key_json);
    rows[0].value[FX_COL_UPDATED] = "\"2027-01-14T09:07:00Z\"";
    rows[1] = fx_changed_row(fx_quoted(fx_resv_two), key_json);
    rows[1].value[FX_COL_CREATED] = "\"2027-01-14T09:00:00.999Z\"";
    CHECK_EQ_U64(test, parse_op(D1_OP_RESV_CHANGED, fx_answer(rows, 2), raw), OUTCALL_OUTCOME_OK);
    CHECK_EQ_I64(test, put_at(0).updated_utc, UPDATED_UTC);
    CHECK_EQ_I64(test, put_at(1).created_utc, CREATED_UTC);
}

CTEST_SUITE("d1_parse_resv_rules",
            {"every_broken_reservation_rule_skips_the_row", t_every_broken_reservation_rule_skips_the_row},
            {"a_changed_page_returns_the_key_and_id_of_its_last_row",
             t_a_changed_page_returns_the_key_and_id_of_its_last_row},
            {"a_changed_row_with_a_broken_key_or_id_breaks_the_page",
             t_a_changed_row_with_a_broken_key_or_id_breaks_the_page},
            {"an_empty_changed_page_returns_no_key", t_an_empty_changed_page_returns_no_key},
            {"a_row_with_whole_seconds_and_one_with_milliseconds_both_read",
             t_a_row_with_whole_seconds_and_one_with_milliseconds_both_read})
