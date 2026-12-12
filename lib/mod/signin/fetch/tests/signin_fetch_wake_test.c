#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

static const char *const one_kid[] = {"key-one"};
static signin_fetch_doc doc;

static bool has_wake(uint32_t after_s, uint32_t from_s) {
    const evtest *bench = &signin_fetch_bench_kit()->bench;
    evtest_wake_record wake;
    for (uint32_t index = 0; index < evtest_wake_count(bench); index++) {
        if (evtest_wake(bench, index, &wake) && wake.after_s == after_s && wake.from_s == from_s) return true;
    }
    return false;
}

static uint32_t need_now(void) {
    return fetch_need(signin_fetch_bench_pace()).seconds;
}

static bool answered(void) {
    if (!signin_fetch_bench_begin()) return false;
    signin_fetch_doc_of(&doc, one_kid, 1);
    return signin_fetch_bench_answer(200, doc.text, doc.bytes) == EVTEST_OK;
}

static void t_an_answer_marks_its_ages_and_posts_1(ctest_t *test) {
    CHECK(test, answered());
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->in_flight, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_fresh, 1);
    CHECK_EQ_U64(test, need_now(), 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->wake_s, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_fresh, 0);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, 0);
    CHECK_EQ_U64(test, need_now(), SIGNIN_PACE_PERIOD_S);
    CHECK(test, has_wake(SIGNIN_PACE_PERIOD_S, 0));
}

static void t_the_need_between_ticks_counts_from_the_answer_time(ctest_t *test) {
    CHECK(test, answered());
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    signin_fetch_bench_pass(SIGNIN_PACE_PERIOD_S - 10u);
    CHECK_EQ_U64(test, need_now(), SIGNIN_PACE_PERIOD_S);
    CHECK_EQ_U64(test, fetch_need_at(signin_fetch_bench_pace(), signin_fetch_bench_now()).seconds, 10u);
    CHECK_EQ_U64(test, fetch_need_at(signin_fetch_bench_pace(), INT64_MIN).seconds, SIGNIN_PACE_PERIOD_S);
}

static void t_fetch_now_posts_1(ctest_t *test) {
    CHECK(test, answered());
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_fetch_now(), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->asked, 1);
    CHECK(test, has_wake(1, 0));
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_book()->last_started.reason, SIGNIN_MANUAL);
}

static void t_in_flight_posts_nothing(ctest_t *test) {
    CHECK(test, signin_fetch_bench_begin());
    CHECK_EQ_U64(test, need_now(), 0);
    CHECK_EQ_I64(test, signin_fetch_bench_fetch_now(), EVTEST_OK);
    CHECK_EQ_U64(test, need_now(), 0);
    CHECK_EQ_U64(test, evtest_wake_count(&signin_fetch_bench_kit()->bench), 0);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, answered());
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_fetch_bench_start(2), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->wake_s, SIGNIN_PACE_PERIOD_S - 1u);
    CHECK_EQ_U64(test, need_now(), SIGNIN_PACE_PERIOD_S - 1u);
    CHECK(test, has_wake(SIGNIN_PACE_PERIOD_S - 1u, 0));
}

CTEST_SUITE("signin_fetch_wake", {"an_answer_marks_its_ages_and_posts_1", t_an_answer_marks_its_ages_and_posts_1},
            {"fetch_now_posts_1", t_fetch_now_posts_1},
            {"the_need_between_ticks_counts_from_the_answer_time", t_the_need_between_ticks_counts_from_the_answer_time},
            {"in_flight_posts_nothing", t_in_flight_posts_nothing},
            {"started_posts_need", t_started_posts_need})
