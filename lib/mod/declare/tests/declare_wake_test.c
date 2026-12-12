#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"
#include "lib/mod/declare/tests/declare_fixture.h"

enum { WAIT_S = 60, SMALL_ROWS = 3, REFUSED_REASON = 1 };

static uint32_t wakes(void) {
    return evtest_wake_count(&declare_bench_kit()->bench);
}

static evtest_wake_record only_wake(ctest_t *test) {
    evtest_wake_record wake;
    memset(&wake, 0, sizeof wake);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK(test, evtest_wake(&declare_bench_kit()->bench, 0, &wake));
    return wake;
}

static uint32_t pending(void) {
    return bench_progress()->wake_s;
}

static void t_unsent_rows_post_1(ctest_t *test) {
    evtest_wake_record wake;
    CHECK(test, declare_bench_open(BENCH_MANY, bench_own()));
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), DECLARE_SEND_MAX);
    wake = only_wake(test);
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_U64(test, pending(), 1);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), DECLARE_SEND_MAX);
    CHECK_EQ_U64(test, only_wake(test).after_s, 1);
}

static void t_one_wake_for_the_least_row_wait(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_U64(test, bench_sent(), SMALL_ROWS);
    CHECK_EQ_U64(test, only_wake(test).after_s, 1);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 0);
    CHECK_EQ_U64(test, only_wake(test).after_s, WAIT_S);
    CHECK_EQ_U64(test, pending(), WAIT_S);
    CHECK_EQ_I64(test, declare_bench_tick(WAIT_S - 1u, bench_time() + (int64_t)WAIT_S * BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), SMALL_ROWS);
    CHECK_EQ_U64(test, only_wake(test).after_s, 1);
}

static void t_a_wait_cut_short_by_missed_seconds_asks_for_the_rest(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_tick(19, bench_time() + 20 * (int64_t)BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 0);
    CHECK_EQ_U64(test, only_wake(test).after_s, WAIT_S - 20u);
}

static void t_a_routed_refused_row_posts_1(ctest_t *test) {
    declare_row row;
    uint64_t seq = 0;
    evtest_wake_record wake;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(0, &row, &seq));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, pending(), WAIT_S);
    CHECK_EQ_I64(test, declare_bench_refused_handled(seq, REFUSED_REASON), EVTEST_OK);
    wake = only_wake(test);
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(declare_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, pending(), 1);
}

static void t_a_refusal_of_no_row_of_ours_posts_nothing(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_refused_handled(UINT64_MAX, REFUSED_REASON), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, pending(), WAIT_S);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_FRONT, bench_own()));
    fixture_answer(FIXTURE_ACCEPTS);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_waiting(), 0);
    CHECK_EQ_U64(test, only_wake(test).after_s, 1);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, declare_bench_outputs(), 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, pending(), 0);
}

static void t_an_invalid_own_address_never_asks(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_SMALL, (call_address){0, 0}));
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, declare_bench_need(), 0);
}

CTEST_SUITE("declare_wake", {"unsent_rows_post_1", t_unsent_rows_post_1},
            {"one_wake_for_the_least_row_wait", t_one_wake_for_the_least_row_wait},
            {"a_wait_cut_short_by_missed_seconds_asks_for_the_rest", t_a_wait_cut_short_by_missed_seconds_asks_for_the_rest},
            {"a_routed_refused_row_posts_1", t_a_routed_refused_row_posts_1},
            {"a_refusal_of_no_row_of_ours_posts_nothing", t_a_refusal_of_no_row_of_ours_posts_nothing},
            {"started_posts_need", t_started_posts_need},
            {"an_invalid_own_address_never_asks", t_an_invalid_own_address_never_asks})
