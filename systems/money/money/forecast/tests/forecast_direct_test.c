#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_direct.h"

enum { NIGHT = 20800, MADE = 1790000000, MICROS = 1000000 };

static direct_sink sink;
static forecast_nights nights;

static money_forecast_put good_put(void) {
    money_forecast_put put;
    memset(&put, 0, sizeof put);
    put.call = (call_request){.starts = 1, .address = {.system = 2, .slot = 1}};
    put.call.ticket = (call_ticket){.conn = 7, .person = 1, .tool = MONEY_TOOL_SET_NIGHT_FORECAST,
                                    .caller = CALL_CALLER_PERSON};
    put.night = NIGHT;
    put.expected_cents = 5000;
    return put;
}

static bool refused_with(uint8_t reason) {
    money_forecast_rejected rejected;
    money_answered_money answered;
    if (sink.commits != 2 || sink.kinds[0] != MONEY_FORECAST_REJECTED || sink.kinds[1] != MONEY_ANSWERED_MONEY) return false;
    memcpy(&rejected, sink.bytes[0], sizeof rejected);
    memcpy(&answered, sink.bytes[1], sizeof answered);
    return rejected.reason == reason && answered.reason == reason && answered.outcome == MONEY_OUTCOME_REFUSED;
}

static void t_a_good_put_is_set_and_answered(ctest_t *test) {
    money_forecast_put put = good_put();
    forecast_direct_put(&put, &nights, (int64_t)MADE * MICROS, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.kinds[0], MONEY_FORECAST_SET);
    CHECK_EQ_U64(test, sink.kinds[1], MONEY_ANSWERED_MONEY);
}

static void t_reserved_byte_not_zero_is_a_bad_field(ctest_t *test) {
    money_forecast_put put = good_put();
    for (uint32_t index = 0; index < sizeof put.reserved; index++) {
        memset(put.reserved, 0, sizeof put.reserved);
        put.reserved[index] = 1;
        forecast_direct_put(&put, &nights, (int64_t)MADE * MICROS, &sink);
        CHECK(test, refused_with(MONEY_FORECAST_REJECT_BAD_FIELD));
    }
}

static void t_a_call_with_too_many_argument_bytes_is_dropped(ctest_t *test) {
    money_forecast_put put = good_put();
    put.call.args_bytes = CALL_ARGS_MAX;
    forecast_direct_put(&put, &nights, (int64_t)MADE * MICROS, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    put.call.args_bytes = CALL_ARGS_MAX + 1u;
    forecast_direct_put(&put, &nights, (int64_t)MADE * MICROS, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    CHECK_EQ_U64(test, sink.commits, 0);
}

static void t_a_call_with_a_reserved_byte_is_dropped(ctest_t *test) {
    money_forecast_put put = good_put();
    put.call.ticket.reserved = 1;
    forecast_direct_put(&put, &nights, (int64_t)MADE * MICROS, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_a_view_of_the_wrong_size_decides_nothing(ctest_t *test) {
    money_forecast_put put = good_put();
    ev_view_read reads[1] = {{.state = &nights, .bytes = sizeof(forecast_nights) - 8u}};
    ev_view view = {.reads = reads, .read_count = 1};
    ev_head head = {.len = sizeof put, .kind = MONEY_FORECAST_PUT, .seq = 1, .time_us = (int64_t)MADE * MICROS};
    ev_out out = {.reserve = NULL, .commit = NULL, .host = &sink};
    memset(&sink, 0, sizeof sink);
    forecast_module.handlers[0].handle(&view, &head, (const unsigned char *)&put, &out);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

CTEST_SUITE("forecast_direct",
            {"a_good_put_is_set_and_answered", t_a_good_put_is_set_and_answered},
            {"reserved_byte_not_zero_is_a_bad_field", t_reserved_byte_not_zero_is_a_bad_field},
            {"a_call_with_too_many_argument_bytes_is_dropped", t_a_call_with_too_many_argument_bytes_is_dropped},
            {"a_call_with_a_reserved_byte_is_dropped", t_a_call_with_a_reserved_byte_is_dropped},
            {"a_view_of_the_wrong_size_decides_nothing", t_a_view_of_the_wrong_size_decides_nothing})
