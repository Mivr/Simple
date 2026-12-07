#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"
#include "lib/mod/declare/tests/declare_fixture.h"

enum { LONG_TICKS = 130, FRONT_ROWS = 6 };

static uint32_t accepted_rows(void) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) count += bench_progress()->rows[place].accepted;
    return count;
}

static void t_a_verdict_emitted_in_the_step_is_folded_by_the_same_step(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_FRONT, bench_own()));
    fixture_answer(FIXTURE_ACCEPTS);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), FRONT_ROWS);
    CHECK_EQ_U64(test, accepted_rows(), FRONT_ROWS);
    CHECK_EQ_U64(test, bench_waiting(), 0);
}

static void t_an_accepted_table_is_not_declared_again(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_FRONT, bench_own()));
    fixture_answer(FIXTURE_ACCEPTS);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK(test, bench_silent(LONG_TICKS));
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, declare_bench_outputs(), 0);
    CHECK(test, bench_silent(LONG_TICKS));
}

static void t_rows_the_table_refuses_are_sent_again_after_a_start(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_FRONT, bench_own()));
    fixture_answer(FIXTURE_TOOLS_ONLY);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_OK);
    CHECK_EQ_U64(test, accepted_rows(), 2);
    CHECK_EQ_U64(test, bench_waiting(), 0);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 0);
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), FRONT_ROWS - 2u);
    CHECK(test, bench_row_is(0, DECLARE_ENDPOINT, 0));
    CHECK(test, bench_row_is(1, DECLARE_SERVER, 0));
    CHECK(test, bench_row_is(2, DECLARE_FAMILY, 0));
    CHECK(test, bench_row_is(3, DECLARE_ACTION, 0));
}

static void t_the_answer_of_a_refused_start_never_comes_and_the_tick_asks_again(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_SMALL, bench_own()));
    fixture_answer(FIXTURE_ACCEPTS);
    bench_refuse(true);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_REFUSED);
    CHECK_EQ_U64(test, accepted_rows(), 0);
    bench_refuse(false);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 3);
    CHECK_EQ_U64(test, accepted_rows(), 3);
}

static void t_a_row_sent_again_is_answered_again(ctest_t *test) {
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_silent(60));
    fixture_answer(FIXTURE_ACCEPTS);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 3);
    CHECK_EQ_U64(test, accepted_rows(), 3);
    CHECK(test, bench_silent(LONG_TICKS));
}

CTEST_SUITE("declare_answer",
            {"a_verdict_emitted_in_the_step_is_folded_by_the_same_step", t_a_verdict_emitted_in_the_step_is_folded_by_the_same_step},
            {"an_accepted_table_is_not_declared_again", t_an_accepted_table_is_not_declared_again},
            {"rows_the_table_refuses_are_sent_again_after_a_start", t_rows_the_table_refuses_are_sent_again_after_a_start},
            {"a_refused_start_is_answered_after_the_next_tick", t_the_answer_of_a_refused_start_never_comes_and_the_tick_asks_again},
            {"a_row_sent_again_is_answered_again", t_a_row_sent_again_is_answered_again})
