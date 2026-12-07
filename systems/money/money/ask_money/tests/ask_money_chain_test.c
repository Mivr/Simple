#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { SET = MONEY_TOOL_SET_NIGHT_FORECAST, GET = MONEY_TOOL_GET_NIGHT_INCOME };

static const int64_t call_time_us = 1796227200000000;

_Static_assert(ASK_MONEY_HAS_LOW == FORECAST_PART_LOW && ASK_MONEY_HAS_HIGH == FORECAST_PART_HIGH,
               "the ask declares low and high as the forecast reads them");
_Static_assert(ASK_MONEY_HAS_BAR == FORECAST_PART_BAR && ASK_MONEY_HAS_DOOR == FORECAST_PART_DOOR,
               "the ask declares bar and door as the forecast reads them");

static bool output_found(uint16_t kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    uint32_t count = evtest_output_count(&ask_money_bench_kit()->bench);
    for (uint32_t index = 0; index < count; index++) {
        if (evtest_output(&ask_money_bench_kit()->bench, index, &head, payload) && head.kind == kind) {
            *bytes = head.len;
            return true;
        }
    }
    return false;
}

static bool answered_of(money_answered_money *answered) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    if (!output_found(MONEY_ANSWERED_MONEY, &payload, &bytes) || bytes < sizeof *answered) return false;
    memcpy(answered, payload, sizeof *answered);
    return true;
}

static void t_a_set_call_is_answered_by_the_forecast_module(ctest_t *test) {
    const char *arguments = "{\"date\":\"2026-12-12\",\"expected\":1450,\"low\":1200,\"bar\":1100,\"door\":350}";
    money_answered_money answered;
    const forecast_record *stored = NULL;
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, ask_money_bench_step(SET, arguments, call_time_us), EVTEST_OK);
    CHECK(test, answered_of(&answered));
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.call.args_bytes, strlen(arguments));
    stored = forecast_find(bench_forecasts(), ask_money_bench_night("2026-12-12"));
    CHECK(test, stored != NULL);
    if (stored == NULL) return;
    CHECK_EQ_U64(test, stored->has, FORECAST_PART_LOW | FORECAST_PART_BAR | FORECAST_PART_DOOR);
    CHECK_EQ_I64(test, stored->expected_cents, 145000);
    CHECK_EQ_I64(test, stored->low_cents, 120000);
    CHECK_EQ_I64(test, stored->high_cents, 0);
    CHECK_EQ_I64(test, stored->bar_cents, 110000);
    CHECK_EQ_I64(test, stored->door_cents, 35000);
    CHECK_EQ_U64(test, stored->source, MONEY_FORECAST_HAND);
    CHECK_EQ_I64(test, stored->made_utc, call_time_us / 1000000);
}

static void t_the_same_set_again_is_unchanged(ctest_t *test) {
    const char *arguments = "{\"date\":\"2026-12-12\",\"expected\":1000000,\"high\":1000000}";
    money_answered_money answered;
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, ask_money_bench_step(SET, arguments, call_time_us), EVTEST_OK);
    CHECK_EQ_I64(test, ask_money_bench_step(SET, arguments, call_time_us + 1000000), EVTEST_OK);
    CHECK(test, answered_of(&answered));
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, forecast_stored(bench_forecasts()), 1);
}

static void t_a_bad_call_in_a_step_is_answered_by_the_ask_alone(ctest_t *test) {
    money_answered_money answered;
    CHECK(test, ask_money_bench_reset());
    CHECK_EQ_I64(test, ask_money_bench_step(SET, "{\"date\":\"2026-12-12\",\"expected\":10,\"low\":11}", call_time_us), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&ask_money_bench_kit()->bench), 1);
    CHECK(test, answered_of(&answered));
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_BAD_ARGUMENTS);
    CHECK_EQ_U64(test, forecast_stored(bench_forecasts()), 0);
    CHECK_EQ_I64(test, ask_money_bench_step(GET, "{\"date\":\"2026-12-12\"}", call_time_us), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&ask_money_bench_kit()->bench), 1);
    CHECK(test, answered_of(&answered));
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_READ);
}

CTEST_SUITE("ask_money_chain",
            {"a_set_call_is_answered_by_the_forecast_module", t_a_set_call_is_answered_by_the_forecast_module},
            {"the_same_set_again_is_unchanged", t_the_same_set_again_is_unchanged},
            {"a_bad_call_in_a_step_is_answered_by_the_ask_alone", t_a_bad_call_in_a_step_is_answered_by_the_ask_alone})
