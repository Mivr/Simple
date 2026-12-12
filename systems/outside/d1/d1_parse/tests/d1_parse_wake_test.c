#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { AT_S = 7000, TICKS_MOST = D1_PARSE_SLICES_MAX + 2, ROOM_BYTES = 14584 };

static const char series_prefix[] = "3a3a3a3a-0000-4000-8000-00000000";

static evtest_wake_record seen;

static uint32_t wakes(void) {
    uint32_t count = evtest_wake_count(&d1_parse_bench_kit()->bench);
    memset(&seen, 0, sizeof seen);
    if (count > 0) (void)evtest_wake(&d1_parse_bench_kit()->bench, 0, &seen);
    return count;
}

static core_str_t series_body(size_t count) {
    static fx_row rows[D1_PARSE_SERIES_PAGE];
    for (size_t place = 0; place < count; place++) {
        rows[place] = fx_series_row(fx_quoted(fx_numbered_id(series_prefix, place + 1)), "\"Серия\"");
    }
    return fx_answer(rows, count);
}

static bool walk_open(size_t rows) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    if (!d1_parse_bench_open() || d1_parse_bench_go(D1_OP_SERIES, &arg) == 0) return false;
    return d1_parse_bench_answer_blob(BENCH_HTTP_OK, series_body(rows)) == EVTEST_OK;
}

static void t_walking_posts_1(ctest_t *test) {
    CHECK(test, walk_open(D1_PARSE_SERIES_PAGE));
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 1);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, 0);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->wake_s, 1);
}

static void t_a_walking_tick_posts_1_from_its_second(ctest_t *test) {
    CHECK(test, walk_open(D1_PARSE_SERIES_PAGE));
    CHECK_EQ_I64(test, d1_parse_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 1);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->tick_at_s, AT_S);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, AT_S);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->wake_s, 1);
}

static void t_the_last_slice_posts_nothing(ctest_t *test) {
    uint32_t ticks = 0;
    CHECK(test, walk_open(D1_PARSE_SERIES_PAGE));
    while (d1_parse_bench_walk()->walking != 0 && ticks < TICKS_MOST) {
        CHECK_EQ_I64(test, d1_parse_bench_tick_at(AT_S + ticks), EVTEST_OK);
        ticks++;
    }
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 0);
    CHECK(test, bench_result(NULL));
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->wake_s, 0);
}

static void t_a_tick_with_no_walk_posts_nothing(ctest_t *test) {
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, d1_parse_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, bench_total(), 0);
}

static void t_a_one_slice_page_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(D1_PARSE_SLICE_ROWS - 1u));
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 0);
    CHECK(test, bench_result(NULL));
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_a_restart_ends_the_walk_and_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(D1_PARSE_SERIES_PAGE));
    CHECK_EQ_I64(test, evtest_kit_start(d1_parse_bench_kit(), 2, 0), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->walking, 0);
    CHECK_EQ_U64(test, d1_parse_bench_walk()->wake_s, 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, d1_parse_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_the_need_is_1_while_walking_and_none_otherwise(ctest_t *test) {
    static d1_parse_walk walk;
    memset(&walk, 0, sizeof walk);
    CHECK_EQ_U64(test, d1_parse_need(&walk, INT64_MIN).seconds, 0);
    walk.walking = 1;
    CHECK_EQ_U64(test, d1_parse_need(&walk, 0).seconds, 1);
    CHECK(test, !d1_parse_need(&walk, 0).data_time);
    CHECK_EQ_U64(test, d1_parse_need(NULL, 0).seconds, 0);
}

static void t_the_probe_names_the_walk_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(d1_parse_clock_probe.selector, "d1.walk") == 0);
    CHECK_EQ_U64(test, d1_parse_clock_probe.wake_offset, offsetof(d1_parse_walk, wake_s));
    CHECK(test, d1_parse_clock_probe.need == d1_parse_need_view);
    CHECK_EQ_U64(test, d1_parse_module.scratch_bytes, ROOM_BYTES);
}

CTEST_SUITE("d1_parse_wake", {"walking_posts_1", t_walking_posts_1},
            {"a_walking_tick_posts_1_from_its_second", t_a_walking_tick_posts_1_from_its_second},
            {"the_last_slice_posts_nothing", t_the_last_slice_posts_nothing},
            {"a_tick_with_no_walk_posts_nothing", t_a_tick_with_no_walk_posts_nothing},
            {"a_one_slice_page_posts_nothing", t_a_one_slice_page_posts_nothing},
            {"a_restart_ends_the_walk_and_posts_nothing", t_a_restart_ends_the_walk_and_posts_nothing},
            {"the_need_is_1_while_walking_and_none_otherwise", t_the_need_is_1_while_walking_and_none_otherwise},
            {"the_probe_names_the_walk_and_its_wake", t_the_probe_names_the_walk_and_its_wake})
