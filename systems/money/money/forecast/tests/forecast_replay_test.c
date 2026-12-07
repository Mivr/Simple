#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

static forecast_nights live;
static uint32_t sets;
static uint32_t rejections;
static uint32_t answers;
static uint32_t foreign;

static void tally_outputs(void) {
    for (uint32_t index = 0; index < forecast_bench_count(); index++) {
        uint16_t kind = forecast_bench_kind(index);
        if (kind == MONEY_FORECAST_SET) sets++;
        else if (kind == MONEY_FORECAST_REJECTED) rejections++;
        else if (kind == MONEY_ANSWERED_MONEY) answers++;
        else foreign++;
    }
}

static void put(int32_t night, int64_t expected_cents, int64_t made_utc) {
    forecast_record record = bench_record(night, expected_cents, made_utc);
    (void)bench_put_at(&record, true);
    tally_outputs();
}

static void run_a_mixed_history(void) {
    forecast_record hand = bench_every_part(BENCH_NIGHT + 3, BENCH_MADE + 900);
    sets = rejections = answers = foreign = 0;
    put(BENCH_NIGHT + 5, 81000, BENCH_MADE);
    put(BENCH_NIGHT, 64000, BENCH_MADE);
    put(BENCH_NIGHT + 3, 72000, BENCH_MADE);
    (void)bench_put_at(&hand, true);
    tally_outputs();
    put(BENCH_NIGHT + 3, 70000, BENCH_MADE);
    put(BENCH_NIGHT, 64000, BENCH_MADE);
    put(BENCH_NIGHT, 66000, BENCH_MADE);
    put(MONEY_NIGHT_MAX + 1, 1000, BENCH_MADE);
    put(BENCH_NIGHT + 1, -5, BENCH_MADE);
    put(BENCH_NIGHT + 7, 55000, BENCH_MADE);
    (void)bench_clear(BENCH_NIGHT + 5);
    live = *bench_nights();
}

static void t_history_produces_the_expected_facts(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    run_a_mixed_history();
    CHECK_EQ_U64(test, sets, 6);
    CHECK_EQ_U64(test, rejections, 3);
    CHECK_EQ_U64(test, answers, 10);
    CHECK_EQ_U64(test, live.n_nights, 3);
    CHECK_EQ_U64(test, live.n_rejected, 3);
    CHECK_EQ_I64(test, forecast_find(&live, BENCH_NIGHT)->expected_cents, 66000);
    CHECK_EQ_I64(test, forecast_find(&live, BENCH_NIGHT + 3)->made_utc, BENCH_MADE + 900);
    CHECK(test, forecast_find(&live, BENCH_NIGHT + 5) == NULL);
}

static void t_replaying_the_log_rebuilds_the_same_table(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    run_a_mixed_history();
    CHECK_EQ_I64(test, evtest_kit_refold(forecast_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_nights(), sizeof live, &live, sizeof live);
}

static void t_only_facts_and_answers_are_produced(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    run_a_mixed_history();
    CHECK_EQ_U64(test, foreign, 0);
    CHECK_EQ_U64(test, sets + rejections + answers, 19);
}

static void t_a_put_through_the_step_folds_the_set_fact(ctest_t *test) {
    forecast_record put_record = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&put_record, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_nights()->n_nights, 1);
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, BENCH_MADE);
}

static void t_an_identical_put_through_the_step_stores_nothing(ctest_t *test) {
    forecast_record put_record = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&put_record, true), EVTEST_OK);
    put_record.made_utc = BENCH_MADE + 60;
    CHECK_EQ_I64(test, bench_put_at(&put_record, true), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_count(), 1);
    CHECK_EQ_U64(test, forecast_bench_kind(0), MONEY_ANSWERED_MONEY);
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, BENCH_MADE);
}

static void t_a_refusal_through_the_step_is_stored_and_counted(ctest_t *test) {
    forecast_record bad = bench_record(MONEY_NIGHT_MIN - 1, 5, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK_EQ_I64(test, bench_put_at(&bad, true), EVTEST_OK);
    CHECK_EQ_U64(test, bench_nights()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_nights()->n_nights, 0);
}

CTEST_SUITE("forecast_replay",
            {"history_produces_the_expected_facts", t_history_produces_the_expected_facts},
            {"replaying_the_log_rebuilds_the_same_table", t_replaying_the_log_rebuilds_the_same_table},
            {"only_facts_and_answers_are_produced", t_only_facts_and_answers_are_produced},
            {"a_put_through_the_step_folds_the_set_fact", t_a_put_through_the_step_folds_the_set_fact},
            {"an_identical_put_through_the_step_stores_nothing", t_an_identical_put_through_the_step_stores_nothing},
            {"a_refusal_through_the_step_is_stored_and_counted", t_a_refusal_through_the_step_is_stored_and_counted})
