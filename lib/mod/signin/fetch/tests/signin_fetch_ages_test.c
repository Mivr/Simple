#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

enum { WEEK_S = 604800, DAY_AND_HOUR_S = 90000, MINUTE_AND_SECOND_S = 61 };

static const char *const one_kid[] = {"key-one"};
static signin_fetch_doc doc;

static bool answered(void) {
    if (!signin_fetch_bench_begin()) return false;
    signin_fetch_doc_of(&doc, one_kid, 1);
    return signin_fetch_bench_answer(200, doc.text, doc.bytes) == EVTEST_OK;
}

static void check_agree(ctest_t *test) {
    const signin_pace *pace = signin_fetch_bench_pace();
    const signin_store *keys = signin_fetch_bench_keys();
    CHECK_EQ_U64(test, keys->age_known, 1);
    CHECK_EQ_U64(test, keys->age_s, (uint64_t)pace->ok_age_s + 1u);
}

static void check_jump(ctest_t *test, uint32_t jump_s) {
    CHECK(test, answered());
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_fresh, 1);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(jump_s - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->age_s, jump_s);
    check_agree(test);
    CHECK_EQ_I64(test, signin_fetch_bench_tick(0), EVTEST_OK);
    check_agree(test);
}

static void t_a_week_long_jump_ages_both_counters(ctest_t *test) {
    check_jump(test, WEEK_S);
    CHECK(test, signin_fetch_bench_pace()->ok_age_s >= SIGNIN_PACE_PERIOD_S);
    CHECK(test, signin_fetch_bench_keys()->age_s >= SIGNIN_KEYS_MAX_AGE_S);
}

static void t_a_jump_of_a_day_and_an_hour_ages_both_counters(ctest_t *test) {
    check_jump(test, DAY_AND_HOUR_S);
    CHECK(test, signin_fetch_bench_pace()->ok_age_s >= SIGNIN_PACE_PERIOD_S);
    CHECK(test, signin_fetch_bench_keys()->age_s >= SIGNIN_KEYS_MAX_AGE_S);
}

static void t_a_jump_of_a_minute_and_a_second_ages_both_counters(ctest_t *test) {
    check_jump(test, MINUTE_AND_SECOND_S);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, MINUTE_AND_SECOND_S);
}

static void t_without_a_jump_the_counters_agree_too(ctest_t *test) {
    check_jump(test, 1);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->ok_age_s, 1);
}

CTEST_SUITE("signin_fetch_ages",
            {"a_week_long_jump_ages_both_counters", t_a_week_long_jump_ages_both_counters},
            {"a_jump_of_a_day_and_an_hour_ages_both_counters", t_a_jump_of_a_day_and_an_hour_ages_both_counters},
            {"a_jump_of_a_minute_and_a_second_ages_both_counters",
             t_a_jump_of_a_minute_and_a_second_ages_both_counters},
            {"without_a_jump_the_counters_agree_too", t_without_a_jump_the_counters_agree_too})
