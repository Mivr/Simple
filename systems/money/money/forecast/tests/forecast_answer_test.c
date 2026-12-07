#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

enum { MICROS = 1000000 };

static void t_a_new_night_answers_changed_with_nothing_replaced(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    bench_answer answer = {.outcome = MONEY_OUTCOME_CHANGED, .night = BENCH_NIGHT};
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_is_answered(1, &answer));
}

static void t_a_replacing_change_carries_the_replaced_record(ctest_t *test) {
    forecast_record stored = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE + 60);
    bench_answer answer = {.outcome = MONEY_OUTCOME_CHANGED, .night = BENCH_NIGHT, .replaced = &stored};
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_is_answered(1, &answer));
    stored.source = MONEY_FORECAST_HAND;
    CHECK(test, !forecast_bench_is_answered(1, &answer));
}

static void t_an_unchanged_put_answers_unchanged_and_emits_no_fact(ctest_t *test) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    bench_answer answer = {.outcome = MONEY_OUTCOME_UNCHANGED, .night = BENCH_NIGHT};
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    CHECK_EQ_I64(test, bench_put_at(&stored, false), EVTEST_OK);
    CHECK(test, bench_only_answer(&answer));
}

static void t_a_refused_put_answers_refused_with_its_reason(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, -5, BENCH_MADE);
    bench_answer answer = {.outcome = MONEY_OUTCOME_REFUSED, .reason = FORECAST_REJECT_BAD_AMOUNT,
                           .night = BENCH_NIGHT};
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, forecast_bench_is_rejected(0, BENCH_NIGHT, FORECAST_REJECT_BAD_AMOUNT));
    CHECK(test, forecast_bench_is_answered(1, &answer));
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    forecast_record good = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    forecast_record bad = bench_record(MONEY_NIGHT_MAX + 1, 5, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&good, false), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(forecast_bench_count() - 1u), MONEY_ANSWERED_MONEY);
    CHECK_EQ_I64(test, bench_put_at(&bad, false), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(forecast_bench_count() - 1u), MONEY_ANSWERED_MONEY);
    CHECK(test, bench_store(&good));
    CHECK_EQ_I64(test, bench_put_at(&good, false), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_kind(forecast_bench_count() - 1u), MONEY_ANSWERED_MONEY);
}

static void t_only_one_answer_is_given_to_a_request(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    uint32_t answers = 0;
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&put, true), EVTEST_OK);
    for (uint32_t index = 0; index < forecast_bench_count(); index++) {
        if (forecast_bench_kind(index) == MONEY_ANSWERED_MONEY) answers++;
    }
    CHECK_EQ_U64(test, answers, 1);
}

static void t_the_answer_copies_the_call_whole(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    money_forecast_put sent = bench_put_of(&put);
    const unsigned char *payload = NULL;
    ev_head head;
    CHECK(test, forecast_bench_open());
    sent.call.starts = 77;
    sent.call.ticket.person = 9;
    sent.call.ticket.tool = 5;
    sent.call.address.slot = 4;
    CHECK_EQ_I64(test, forecast_bench_put(&sent, (int64_t)BENCH_MADE * MICROS, false), EVTEST_OK);
    CHECK(test, evtest_output(&forecast_bench_kit()->bench, 1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, MONEY_ANSWERED_MONEY);
    CHECK_EQ_MEM(test, payload, sizeof sent.call, &sent.call, sizeof sent.call);
}

static void t_the_outputs_are_caused_by_the_put_in_its_step(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    uint64_t cause;
    CHECK(test, forecast_bench_open());
    cause = evtest_next_seq(&forecast_bench_kit()->bench);
    CHECK_EQ_I64(test, bench_put_at(&put, false), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&forecast_bench_kit()->bench, cause, (int64_t)BENCH_MADE * MICROS));
    CHECK(test, !evtest_outputs_caused_by(&forecast_bench_kit()->bench, cause, (int64_t)BENCH_MADE * MICROS + 1));
}

static void expect_dropped(ctest_t *test, const money_forecast_put *sent) {
    CHECK_EQ_I64(test, forecast_bench_put(sent, (int64_t)BENCH_MADE * MICROS, false), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_count(), 0);
}

static void t_a_call_outside_its_ranges_is_dropped_without_an_answer(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    money_forecast_put sent = bench_put_of(&put);
    CHECK(test, forecast_bench_open());
    sent.call.ticket.tool = CALL_TOOL_MAX + 1;
    expect_dropped(test, &sent);
    sent = bench_put_of(&put);
    sent.call.ticket.caller = 0;
    expect_dropped(test, &sent);
    sent = bench_put_of(&put);
    sent.call.address.system = 0;
    expect_dropped(test, &sent);
    sent.call.address.system = CALL_SYSTEM_MAX + 1;
    expect_dropped(test, &sent);
    sent = bench_put_of(&put);
    sent.call.address.slot = CALL_SLOT_MAX + 1;
    expect_dropped(test, &sent);
}

CTEST_SUITE("forecast_answer",
            {"a_new_night_answers_changed_with_nothing_replaced", t_a_new_night_answers_changed_with_nothing_replaced},
            {"a_replacing_change_carries_the_replaced_record", t_a_replacing_change_carries_the_replaced_record},
            {"an_unchanged_put_answers_unchanged_and_emits_no_fact",
             t_an_unchanged_put_answers_unchanged_and_emits_no_fact},
            {"a_refused_put_answers_refused_with_its_reason", t_a_refused_put_answers_refused_with_its_reason},
            {"every_request_ends_with_answered", t_every_request_ends_with_answered},
            {"only_one_answer_is_given_to_a_request", t_only_one_answer_is_given_to_a_request},
            {"the_answer_copies_the_call_whole", t_the_answer_copies_the_call_whole},
            {"the_outputs_are_caused_by_the_put_in_its_step", t_the_outputs_are_caused_by_the_put_in_its_step},
            {"a_call_outside_its_ranges_is_dropped_without_an_answer",
             t_a_call_outside_its_ranges_is_dropped_without_an_answer})
