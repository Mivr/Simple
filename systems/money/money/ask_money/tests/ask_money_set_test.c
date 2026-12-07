#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { SET = MONEY_TOOL_SET_NIGHT_FORECAST };

static money_forecast_put put_of(const char *date, int64_t expected_cents) {
    money_forecast_put put;
    memset(&put, 0, sizeof put);
    put.night = ask_money_bench_night(date);
    put.expected_cents = expected_cents;
    return put;
}

static void check_expected(ctest_t *test, const char *arguments, const char *date, int64_t cents) {
    money_forecast_put put = put_of(date, cents);
    CHECK(test, ask_money_bench_put_is(arguments, &put));
}

static void check_refused_amount(ctest_t *test, const char *arguments, const char *message) {
    CHECK(test, ask_money_bench_refused(SET, arguments, message));
}

static void t_euro_amounts_parse_exactly_from_the_number_text(ctest_t *test) {
    money_forecast_put put = put_of("2026-12-18", 100000000);
    CHECK(test, ask_money_bench_reset());
    check_expected(test, "{\"date\":\"2026-12-12\",\"expected\":1450}", "2026-12-12", 145000);
    check_expected(test, "{\"date\":\"2026-12-13\",\"expected\":1450.5}", "2026-12-13", 145050);
    check_expected(test, "{\"date\":\"2026-12-14\",\"expected\":1450.50}", "2026-12-14", 145050);
    check_expected(test, "{\"date\":\"2026-12-15\",\"expected\":0.07}", "2026-12-15", 7);
    check_expected(test, "{\"date\":\"2026-12-16\",\"expected\":0}", "2026-12-16", 0);
    check_expected(test, "{\"date\":\"2026-12-17\",\"expected\":1000000}", "2026-12-17", 100000000);
    put.has = ASK_MONEY_HAS_HIGH;
    put.high_cents = 100000000;
    CHECK(test, ask_money_bench_put_is("{\"date\":\"2026-12-18\",\"expected\":1000000.00,\"high\":1000000}", &put));
}

static void t_bad_euro_amounts_are_argument_errors(ctest_t *test) {
    static const char expected[] = "expected: give euro as a number from 0 to 1000000 with at most two decimals.";
    static const char low[] = "low: give euro as a number from 0 to 1000000 with at most two decimals.";
    CHECK(test, ask_money_bench_reset());
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":1450.505}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":-1}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":-0}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":1e3}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":1.5E2}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":1000000.01}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":99999999999}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":\"1450\"}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":null}", expected);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":10,\"low\":true}", low);
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":10,\"high\":1.001}",
                         "high: give euro as a number from 0 to 1000000 with at most two decimals.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":10,\"bar\":[1]}",
                         "bar: give euro as a number from 0 to 1000000 with at most two decimals.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":10,\"door\":{}}",
                         "door: give euro as a number from 0 to 1000000 with at most two decimals.");
}

static void t_parts_must_agree_with_expected(ctest_t *test) {
    money_forecast_put put = put_of("2026-12-12", 10000);
    CHECK(test, ask_money_bench_reset());
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"low\":100.01}",
                         "low: must not be above expected.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"high\":99.99}",
                         "high: must not be below expected.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"bar\":60,\"door\":40.01}",
                         "bar, door: together must not be above expected.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"door\":100.01}",
                         "bar, door: together must not be above expected.");
    put.has = ASK_MONEY_HAS_LOW | ASK_MONEY_HAS_HIGH | ASK_MONEY_HAS_BAR | ASK_MONEY_HAS_DOOR;
    put.low_cents = 10000;
    put.high_cents = 10000;
    put.bar_cents = 6000;
    put.door_cents = 4000;
    CHECK(test, ask_money_bench_put_is("{\"date\":\"2026-12-12\",\"expected\":100,\"low\":100,\"high\":100,\"bar\":60,\"door\":40}",
                             &put));
}

static void t_parts_are_read_before_they_are_compared(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"low\":200,\"door\":-1}",
                         "door: give euro as a number from 0 to 1000000 with at most two decimals.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"low\":200,\"high\":50}",
                         "low: must not be above expected.");
    check_refused_amount(test, "{\"date\":\"2026-12-12\",\"expected\":100,\"high\":50,\"bar\":101}",
                         "high: must not be below expected.");
    check_refused_amount(test, "{\"date\":\"bad\",\"expected\":-1}",
                         "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    check_refused_amount(test, "{\"source\":1,\"date\":\"bad\"}", "unknown argument: source.");
}

static void t_absent_parts_are_zero_and_not_declared(ctest_t *test) {
    money_forecast_put put = put_of("2026-12-12", 145000);
    CHECK(test, ask_money_bench_reset());
    put.has = ASK_MONEY_HAS_BAR;
    put.bar_cents = 110000;
    CHECK(test, ask_money_bench_put_is("{\"bar\":1100,\"expected\":1450,\"date\":\"2026-12-12\"}", &put));
    put.has = ASK_MONEY_HAS_LOW | ASK_MONEY_HAS_DOOR;
    put.bar_cents = 0;
    put.low_cents = 0;
    put.door_cents = 0;
    CHECK(test, ask_money_bench_put_is("{\"date\":\"2026-12-12\",\"expected\":1450,\"low\":0,\"door\":0}", &put));
}

static void t_a_set_date_outside_the_nights_is_named(ctest_t *test) {
    CHECK(test, ask_money_bench_reset());
    check_refused_amount(test, "{\"date\":\"1999-12-31\",\"expected\":1}",
                         "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    check_expected(test, "{\"date\":\"2000-01-01\",\"expected\":1}", "2000-01-01", 100);
    check_expected(test, "{\"date\":\"2099-12-31\",\"expected\":1}", "2099-12-31", 100);
}

static void t_a_set_sends_one_forecast_put_with_the_call(ctest_t *test) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    money_forecast_put put;
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, ask_money_bench_ask(SET, "{\"date\":\"2026-12-12\",\"expected\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, ask_money_bench_outputs(), 1);
    CHECK_EQ_U64(test, ask_money_bench_output_kind(0), MONEY_FORECAST_PUT);
    CHECK(test, bench_output_payload(0, &payload, &bytes));
    CHECK_EQ_U64(test, bytes, sizeof put);
    memcpy(&put, payload, sizeof put);
    CHECK_EQ_U64(test, put.call.ticket.tool, SET);
    CHECK_EQ_U64(test, put.call.args_bytes, strlen("{\"date\":\"2026-12-12\",\"expected\":1}"));
    CHECK_EQ_U64(test, put.call.ticket.conn, 0x1122334455667788u);
    CHECK_EQ_U64(test, put.reserved[0] | put.reserved[1] | put.reserved[2], 0);
}

CTEST_SUITE("ask_money_set",
            {"euro_amounts_parse_exactly_from_the_number_text", t_euro_amounts_parse_exactly_from_the_number_text},
            {"bad_euro_amounts_are_argument_errors", t_bad_euro_amounts_are_argument_errors},
            {"parts_must_agree_with_expected", t_parts_must_agree_with_expected},
            {"parts_are_read_before_they_are_compared", t_parts_are_read_before_they_are_compared},
            {"absent_parts_are_zero_and_not_declared", t_absent_parts_are_zero_and_not_declared},
            {"a_set_date_outside_the_nights_is_named", t_a_set_date_outside_the_nights_is_named},
            {"a_set_sends_one_forecast_put_with_the_call", t_a_set_sends_one_forecast_put_with_the_call})
