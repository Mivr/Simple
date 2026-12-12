#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/tests/signin_bench.h"

enum { AT_S = 5, KEY_COUNT = 2, DAY_LESS_TWO = 86398 };

static const int64_t second = SIGNIN_BENCH_SECOND;

static evtest_rc tick_at(uint32_t at_s, uint32_t missed) {
    static signin_bench_record record;
    clock_tick tick = {.missed = missed, .at_s = at_s};
    memset(&record, 0, sizeof record);
    memcpy(record.bytes, &tick, sizeof tick);
    record.length = sizeof tick;
    return signin_bench_step(SIGNIN_BENCH_TICK, &record, signin_bench_t0 + ((int64_t)missed + 1) * second, false);
}

static bool woke(uint32_t after_s, uint32_t from_s) {
    const evtest *bench = &signin_bench_kit()->bench;
    evtest_wake_record wake;
    if (evtest_wake_count(bench) != 1u || !evtest_wake(bench, 0, &wake)) return false;
    return wake.after_s == after_s && wake.from_s == from_s;
}

static uint32_t wakes(void) {
    return evtest_wake_count(&signin_bench_kit()->bench);
}

static bool fetched(void) {
    if (signin_bench_issuer(signin_bench_host, signin_bench_t0) != EVTEST_OK) return false;
    return signin_bench_fetched(signin_bench_host, KEY_COUNT, signin_bench_t0) == EVTEST_OK;
}

static void t_a_new_window_posts_1_then_60(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0), EVTEST_OK);
    CHECK(test, woke(1, 0));
    CHECK_EQ_U64(test, signin_bench_limiter()->wake_s, 1);
    CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, tick_at(AT_S, 0), EVTEST_OK);
    CHECK(test, woke(SIGNIN_LIMITER_WINDOW_S, AT_S));
}

static void t_the_key_age_posts_its_rest_without_a_mark(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK(test, fetched());
    CHECK_EQ_U64(test, signin_bench_limiter()->wake_s, 1);
    CHECK_EQ_I64(test, tick_at(AT_S, 0), EVTEST_OK);
    CHECK(test, woke(SIGNIN_KEYS_MAX_AGE_S - 1u, AT_S));
    CHECK_EQ_U64(test, signin_bench_keys()->age_s, 1);
}

static void t_the_key_expires_at_86400_counted_by_ticks(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK(test, fetched());
    CHECK_EQ_I64(test, tick_at(AT_S, DAY_LESS_TWO), EVTEST_OK);
    CHECK(test, woke(1, AT_S));
    CHECK_EQ_U64(test, signin_bench_keys()->age_s, SIGNIN_KEYS_MAX_AGE_S - 1u);
    CHECK_EQ_I64(test, tick_at(AT_S + 1u, 0), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, signin_bench_keys()->age_s, SIGNIN_KEYS_MAX_AGE_S);
}

static void t_started_posts_nothing(ctest_t *test) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    CHECK(test, signin_bench_open());
    CHECK(test, fetched());
    CHECK_EQ_I64(test, signin_bench_received(&call, signin_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_start(2, signin_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, signin_bench_limiter()->wake_s, 0);
}

CTEST_SUITE("signin_wake", {"a_new_window_posts_1_then_60", t_a_new_window_posts_1_then_60},
            {"the_key_age_posts_its_rest_without_a_mark", t_the_key_age_posts_its_rest_without_a_mark},
            {"the_key_expires_at_86400_counted_by_ticks", t_the_key_expires_at_86400_counted_by_ticks},
            {"started_posts_nothing", t_started_posts_nothing})
