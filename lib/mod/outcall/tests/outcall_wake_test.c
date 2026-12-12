#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/tests/outcall_bench.h"

static const int64_t second = 1000000;

enum { LOST_DEFAULT_S = 30, HOLD_S = 120, ANOTHER_SERVICE = 3 };

static const evtest *bench(void) {
    return &outcall_bench_kit()->bench;
}

static evtest_wake_record only_wake(ctest_t *test) {
    evtest_wake_record wake = {0};
    CHECK_EQ_U64(test, evtest_wake_count(bench()), 1);
    CHECK(test, evtest_wake(bench(), 0, &wake));
    return wake;
}

static void open_started(ctest_t *test) {
    CHECK(test, outcall_bench_open());
    CHECK_EQ_I64(test, outcall_bench_start(1, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(bench()), 0);
}

static void t_a_want_posts_1(ctest_t *test) {
    evtest_wake_record wake;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    wake = only_wake(test);
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->wake_s, 1);
    CHECK_EQ_I64(test, outcall_bench_want(2, ANOTHER_SERVICE), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(bench()), 0);
}

static void t_a_go_posts_1_then_its_lost_count(ctest_t *test) {
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 1);
    CHECK_EQ_U64(test, only_wake(test).after_s, 1);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].lost_left_s, LOST_DEFAULT_S);
    CHECK_EQ_U64(test, only_wake(test).after_s, LOST_DEFAULT_S);
    CHECK_EQ_U64(test, outcall_need(outcall_bench_calls(), outcall_bench_t0).seconds, LOST_DEFAULT_S);
}

static void t_a_want_with_unknown_time_posts_60(ctest_t *test) {
    outcall_want want = outcall_bench_want_of(1, 1, 0, 1);
    evtest_wake_record wake;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, INT64_MIN), EVTEST_OK);
    wake = only_wake(test);
    CHECK_EQ_U64(test, wake.after_s, 60);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK(test, outcall_need(outcall_bench_calls(), INT64_MIN).data_time);
}

static void t_a_hold_posts_its_seconds(ctest_t *test) {
    outcall_want want = outcall_bench_want_of(1, 1, 0, 2);
    outcall_result result;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_step_want(&want, outcall_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    result = outcall_bench_result_of(outcall_bench_go_seq(1), OUTCALL_OUTCOME_REFUSED, 0, 503);
    result.retry_after_s = HOLD_S;
    CHECK_EQ_I64(test, outcall_bench_result(&result, outcall_bench_t0 + second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_calls()->slots[0].repeat, 1);
    CHECK_EQ_U64(test, evtest_wake_count(bench()), 0);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + 2 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_GO), 0);
    CHECK_EQ_U64(test, only_wake(test).after_s, HOLD_S);
}

static void t_started_posts_need(ctest_t *test) {
    evtest_wake_record wake;
    open_started(test);
    CHECK_EQ_I64(test, outcall_bench_want(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(2, ANOTHER_SERVICE), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_tick(outcall_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_want(3, 1), EVTEST_OK);
    CHECK_EQ_I64(test, outcall_bench_start(2, outcall_bench_t0 + 2 * second), EVTEST_OK);
    CHECK_EQ_U64(test, outcall_bench_count(OUTCALL_BENCH_DONE), 2);
    wake = only_wake(test);
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_U64(test, outcall_bench_calls()->wake_s, 1);
}

CTEST_SUITE("outcall_wake", {"a_want_posts_1", t_a_want_posts_1},
            {"a_go_posts_1_then_its_lost_count", t_a_go_posts_1_then_its_lost_count},
            {"a_want_with_unknown_time_posts_60", t_a_want_with_unknown_time_posts_60},
            {"a_hold_posts_its_seconds", t_a_hold_posts_its_seconds}, {"started_posts_need", t_started_posts_need})
