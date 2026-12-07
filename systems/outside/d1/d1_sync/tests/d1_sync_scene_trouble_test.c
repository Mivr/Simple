#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum {
    WARM = BENCH_NOW + 10,
    HOUR = 3600,
    DAY = 86400,
    HTTP_TOO_MANY = 429,
    HTTP_FORBIDDEN = 403,
    STORM_END = BENCH_NOW + 900
};

static uint8_t trouble_outcome;
static uint16_t trouble_status;
static uint16_t trouble_retry_after;
static uint32_t trouble_times;

static bool cold_start(void) {
    if (!d1_sync_scene_open()) return false;
    scene_run(BENCH_NOW, WARM, NULL);
    return scene_count() == 5;
}

static void answer_trouble(const scene_call *call, d1_ended *ended) {
    (void)call;
    if (trouble_times == 0) return;
    trouble_times--;
    ended->outcome = trouble_outcome;
    ended->http_status = trouble_status;
    ended->retry_after_s = trouble_retry_after;
    memset(ended->done, 0, sizeof ended->done);
}

static void wake(int64_t now_s) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    scene_fold(&sync_run_wanted_entry, &wanted, now_s);
}

static int64_t gap_after(uint8_t outcome, uint16_t status, uint16_t retry_after_s) {
    const scene_call *first, *next;
    trouble_outcome = outcome;
    trouble_status = status;
    trouble_retry_after = retry_after_s;
    trouble_times = 1;
    if (!cold_start()) return -1;
    wake(WARM);
    scene_run(WARM, WARM + 2 * HOUR, answer_trouble);
    first = scene_nth_from(WARM, 0);
    next = scene_nth_from(WARM, 1);
    if (first == NULL || next == NULL) return -1;
    return next->at_utc - first->at_utc;
}

static void t_the_hourly_reconcile_reads_the_table_and_the_missing_ids(ctest_t *test) {
    CHECK(test, cold_start());
    scene_run(WARM, BENCH_NOW + HOUR + 10, NULL);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_ALL, WARM, BENCH_NOW + HOUR - 10), 0);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_ALL, BENCH_NOW + HOUR - 10, BENCH_NOW + HOUR + 10), 2);
    CHECK_EQ_U64(test, scene_between(D1_OP_RESV_MISSING, BENCH_NOW + HOUR - 10, BENCH_NOW + HOUR + 10), 1);
}

static void t_a_rate_limit_without_retry_after_waits_six_minutes(ctest_t *test) {
    CHECK_EQ_I64(test, gap_after(OUTCALL_OUTCOME_LIMITED, HTTP_TOO_MANY, 0), D1_SYNC_LIMITED_WAIT_S + 1);
    CHECK_EQ_U64(test, scene_state()->streak, 0);
}

static void t_a_rate_limit_with_retry_after_waits_as_asked(ctest_t *test) {
    CHECK_EQ_I64(test, gap_after(OUTCALL_OUTCOME_LIMITED, HTTP_TOO_MANY, 1000), 1001);
}

static void t_a_retry_after_longer_than_an_hour_is_cut_to_an_hour(ctest_t *test) {
    CHECK_EQ_I64(test, gap_after(OUTCALL_OUTCOME_LIMITED, HTTP_TOO_MANY, 7200), HOUR + 1);
    CHECK_EQ_I64(test, gap_after(OUTCALL_OUTCOME_UNREACHABLE, 503, UINT16_MAX), HOUR + 1);
}

static void t_refused_credentials_wait_fifteen_minutes(ctest_t *test) {
    CHECK_EQ_I64(test, gap_after(OUTCALL_OUTCOME_UNAUTHORIZED, HTTP_FORBIDDEN, 0), D1_SYNC_UNAUTHORIZED_WAIT_S + 1);
}

static void t_refused_credentials_with_a_longer_retry_after_wait_longer(ctest_t *test) {
    CHECK_EQ_I64(test, gap_after(OUTCALL_OUTCOME_UNAUTHORIZED, HTTP_FORBIDDEN, 2000), 2001);
}

static void t_missing_configuration_stops_every_call(ctest_t *test) {
    trouble_outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
    trouble_status = 0;
    trouble_retry_after = 0;
    trouble_times = 2;
    CHECK(test, d1_sync_scene_open());
    scene_run(BENCH_NOW, BENCH_NOW + HOUR, answer_trouble);
    CHECK_EQ_U64(test, scene_count(), 1);
    CHECK_EQ_U64(test, scene_state()->not_configured, 1);
    CHECK_EQ_U64(test, scene_state()->configured, 0);
    wake(BENCH_NOW + HOUR);
    scene_run(BENCH_NOW + HOUR, BENCH_NOW + HOUR + 60, answer_trouble);
    CHECK_EQ_U64(test, scene_count(), 2);
    scene_run(BENCH_NOW + HOUR + 60, BENCH_NOW + HOUR + 120, answer_trouble);
    CHECK_EQ_U64(test, scene_count(), 2);
    wake(BENCH_NOW + HOUR + 120);
    d1_sync_scene_tick(BENCH_NOW + HOUR + 120, 0, answer_trouble);
    CHECK_EQ_U64(test, scene_count(), 3);
    CHECK_EQ_U64(test, scene_state()->not_configured, 0);
    CHECK_EQ_U64(test, scene_state()->configured, 1);
}

static void t_a_storm_of_sync_now_keeps_one_call_and_the_bucket(ctest_t *test) {
    CHECK(test, cold_start());
    for (int64_t now = WARM; now < STORM_END; now++) {
        for (uint32_t round = 0; round < 4; round++) wake(now);
        d1_sync_scene_tick(now, 0, NULL);
    }
    CHECK_EQ_U64(test, d1_sync_scene_most_in_window(D1_SYNC_OPERATION_NONE, 1), 1);
    CHECK(test, d1_sync_scene_most_in_window(D1_SYNC_OPERATION_NONE, 300) <= 70);
    CHECK(test, scene_between(D1_SYNC_OPERATION_NONE, STORM_END - 300, STORM_END) >= 45);
    CHECK_EQ_U64(test, scene_state()->operation, D1_SYNC_OPERATION_NONE);
}

static void t_a_day_of_pulls_stays_under_the_api_limit(ctest_t *test) {
    CHECK(test, cold_start());
    scene_run(WARM, BENCH_NOW + DAY, NULL);
    CHECK(test, d1_sync_scene_most_in_window(D1_SYNC_OPERATION_NONE, 300) <= 70);
    CHECK(test, scene_count() > 1400);
    CHECK(test, scene_count() < SCENE_CALLS_CAP);
}

CTEST_SUITE("d1_sync_scene_trouble",
            {"the_hourly_reconcile_reads_the_table_and_the_missing_ids",
             t_the_hourly_reconcile_reads_the_table_and_the_missing_ids},
            {"a_rate_limit_without_retry_after_waits_six_minutes",
             t_a_rate_limit_without_retry_after_waits_six_minutes},
            {"a_rate_limit_with_retry_after_waits_as_asked", t_a_rate_limit_with_retry_after_waits_as_asked},
            {"a_retry_after_longer_than_an_hour_is_cut_to_an_hour",
             t_a_retry_after_longer_than_an_hour_is_cut_to_an_hour},
            {"refused_credentials_wait_fifteen_minutes", t_refused_credentials_wait_fifteen_minutes},
            {"refused_credentials_with_a_longer_retry_after_wait_longer",
             t_refused_credentials_with_a_longer_retry_after_wait_longer},
            {"missing_configuration_stops_every_call", t_missing_configuration_stops_every_call},
            {"a_storm_of_sync_now_keeps_one_call_and_the_bucket", t_a_storm_of_sync_now_keeps_one_call_and_the_bucket},
            {"a_day_of_pulls_stays_under_the_api_limit", t_a_day_of_pulls_stays_under_the_api_limit})
