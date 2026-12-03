#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"

static const int64_t second = SIGNIN_FETCH_BENCH_SECOND;
static const int64_t day = 86400 * (int64_t)SIGNIN_FETCH_BENCH_SECOND;

static signin_pace pace;

static const signin_pace *failed_once(uint32_t start_age_s) {
    memset(&pace, 0, sizeof pace);
    pace.issuer_bytes = (uint16_t)strlen(signin_fetch_bench_host);
    memcpy(pace.issuer, signin_fetch_bench_host, pace.issuer_bytes);
    pace.last_call = 3;
    pace.fetches = 3;
    pace.failures = 1;
    pace.start_age_s = start_age_s;
    pace.ok_age_s = 100;
    return &pace;
}

static const signin_pace *fresh_keys(uint32_t ok_age_s) {
    failed_once(ok_age_s);
    pace.failures = 0;
    pace.ok_age_s = ok_age_s;
    return &pace;
}

static uint32_t ticks_to_start(int64_t first_us, int64_t step_us, uint32_t most) {
    for (uint32_t tick = 1; tick <= most; tick++) {
        if (signin_fetch_bench_tick_at(first_us + (int64_t)(tick - 1u) * step_us, 0) != EVTEST_OK) return 0;
        if (signin_fetch_bench_book()->started > 0u) return tick;
    }
    return 0;
}

static bool opened_with(const signin_pace *preset) {
    return signin_fetch_bench_open() && signin_fetch_bench_preset(preset) == EVTEST_OK;
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    int64_t back = signin_fetch_bench_t0 - 30 * day;
    CHECK(test, opened_with(failed_once(0)));
    CHECK_EQ_U64(test, ticks_to_start(back, -second, 100), 60);
    CHECK(test, opened_with(failed_once(0)));
    CHECK_EQ_U64(test, ticks_to_start(INT64_MIN + 1, 0, 100), 60);
    CHECK(test, opened_with(fresh_keys(3590)));
    CHECK_EQ_U64(test, ticks_to_start(back, -day, 100), 10);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.reason, SIGNIN_SCHEDULE);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    int64_t ahead = signin_fetch_bench_t0 + 365 * day;
    CHECK(test, opened_with(failed_once(0)));
    CHECK_EQ_U64(test, ticks_to_start(ahead, day, 100), 60);
    CHECK(test, opened_with(fresh_keys(0)));
    CHECK_EQ_U64(test, ticks_to_start(ahead, 3600 * second, 50), 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, 50);
    CHECK(test, opened_with(fresh_keys(0)));
    CHECK_EQ_U64(test, ticks_to_start(INT64_MAX, 0, 20), 0);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    CHECK(test, opened_with(fresh_keys(5)));
    CHECK_EQ_I64(test, signin_fetch_bench_tick(3600), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.reason, SIGNIN_SCHEDULE);
    failed_once(0);
    pace.failures = 3;
    CHECK(test, opened_with(&pace));
    CHECK_EQ_I64(test, signin_fetch_bench_tick(238), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 0);
    CHECK(test, opened_with(&pace));
    CHECK_EQ_I64(test, signin_fetch_bench_tick(239), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    CHECK(test, signin_fetch_bench_begin());
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(100000), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->ended, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_ended.outcome, OUTCALL_OUTCOME_LOST);
}

static void t_a_tick_of_unknown_time_still_counts(ctest_t *test) {
    CHECK(test, opened_with(fresh_keys(3598)));
    CHECK_EQ_I64(test, signin_fetch_bench_tick_at(INT64_MIN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, 3599);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, 3599);
    CHECK_EQ_I64(test, signin_fetch_bench_tick_at(INT64_MIN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick_at(INT64_MIN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->gos, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->gos, 1);
}

static void t_the_ages_saturate(ctest_t *test) {
    fresh_keys(UINT32_MAX - 1u);
    pace.start_age_s = UINT32_MAX;
    pace.failure_age_s = 7;
    pace.in_flight = 3;
    CHECK(test, opened_with(&pace));
    CHECK_EQ_I64(test, signin_fetch_bench_tick(UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, UINT32_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->start_age_s, UINT32_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failure_age_s, UINT32_MAX);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, UINT32_MAX);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->started, 0);
}

CTEST_SUITE("signin_fetch_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick",
             t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_tick_of_unknown_time_still_counts", t_a_tick_of_unknown_time_still_counts},
            {"the_ages_saturate", t_the_ages_saturate})
