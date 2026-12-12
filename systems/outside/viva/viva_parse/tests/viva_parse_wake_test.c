#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { AT_S = 7000, SHORT_PAGE = 2 * VIVA_PARSE_SLICE_ROWS + 5, TICKS_MOST = 40 };

static evtest_wake_record seen;

static uint32_t wakes(void) {
    uint32_t count = evtest_wake_count(&viva_parse_bench_kit()->bench);
    memset(&seen, 0, sizeof seen);
    if (count > 0) (void)evtest_wake(&viva_parse_bench_kit()->bench, 0, &seen);
    return count;
}

static bool walk_open(uint32_t rows) {
    viva_arg arg = viva_parse_bench_arg();
    arg.page = 1;
    if (!viva_parse_bench_open() || bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) == 0) return false;
    return bench_answer_blob(200, fx_txn_page(rows)) == EVTEST_OK;
}

static void t_an_answer_that_starts_a_walk_posts_1(ctest_t *test) {
    CHECK(test, walk_open(SHORT_PAGE));
    CHECK_EQ_U64(test, bench_walk()->walking, 1);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, 0);
    CHECK_EQ_U64(test, bench_walk()->wake_s, 1);
}

static void t_a_walking_tick_posts_1_from_its_second(ctest_t *test) {
    CHECK(test, walk_open(SHORT_PAGE));
    CHECK_EQ_I64(test, viva_parse_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, bench_walk()->walking, 1);
    CHECK_EQ_U64(test, bench_walk()->tick_at_s, AT_S);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, AT_S);
    CHECK_EQ_U64(test, bench_walk()->wake_s, 1);
}

static void t_the_last_slice_posts_nothing(ctest_t *test) {
    uint32_t ticks = 0;
    CHECK(test, walk_open(SHORT_PAGE));
    while (bench_walk()->walking != 0 && ticks < TICKS_MOST) {
        CHECK_EQ_I64(test, viva_parse_bench_tick_at(AT_S + ticks), EVTEST_OK);
        ticks++;
    }
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK(test, viva_parse_bench_result(NULL));
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, bench_walk()->wake_s, 0);
}

static void t_a_tick_with_no_walk_posts_nothing(ctest_t *test) {
    CHECK(test, viva_parse_bench_open());
    CHECK_EQ_I64(test, viva_parse_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 0);
}

static void t_a_one_slice_page_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(VIVA_PARSE_SLICE_ROWS - 1u));
    CHECK_EQ_U64(test, bench_walk()->walking, 0);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_the_need_is_1_while_walking_and_none_otherwise(ctest_t *test) {
    static viva_parse_walk walk;
    memset(&walk, 0, sizeof walk);
    CHECK_EQ_U64(test, viva_parse_need(&walk, INT64_MIN).seconds, 0);
    walk.walking = 1;
    CHECK_EQ_U64(test, viva_parse_need(&walk, 0).seconds, 1);
    CHECK(test, !viva_parse_need(&walk, 0).data_time);
    CHECK_EQ_U64(test, viva_parse_need(NULL, 0).seconds, 0);
}

static void t_the_probe_names_the_walk_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(viva_parse_clock_probe.selector, "viva.walk") == 0);
    CHECK_EQ_U64(test, viva_parse_clock_probe.wake_offset, offsetof(viva_parse_walk, wake_s));
    CHECK(test, viva_parse_clock_probe.need == viva_parse_need_view);
}

CTEST_SUITE("viva_parse_wake", {"an_answer_that_starts_a_walk_posts_1", t_an_answer_that_starts_a_walk_posts_1},
            {"a_walking_tick_posts_1_from_its_second", t_a_walking_tick_posts_1_from_its_second},
            {"the_last_slice_posts_nothing", t_the_last_slice_posts_nothing},
            {"a_tick_with_no_walk_posts_nothing", t_a_tick_with_no_walk_posts_nothing},
            {"a_one_slice_page_posts_nothing", t_a_one_slice_page_posts_nothing},
            {"the_need_is_1_while_walking_and_none_otherwise", t_the_need_is_1_while_walking_and_none_otherwise},
            {"the_probe_names_the_walk_and_its_wake", t_the_probe_names_the_walk_and_its_wake})
