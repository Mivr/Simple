#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { AT_S = 7000, FULL_PAGE = 100, TWO_GROUPS = 2, SHORT_PAGE = 5, TICKS_MOST = ICASH_PARSE_MENU_SLICES_MAX + 2 };

static evtest_wake_record seen;
static uint64_t walk_go;

static uint32_t wakes(void) {
    uint32_t count = evtest_wake_count(&menu_bench_kit()->bench);
    memset(&seen, 0, sizeof seen);
    if (count > 0) (void)evtest_wake(&menu_bench_kit()->bench, 0, &seen);
    return count;
}

static bool walk_open(uint32_t rows) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answered;
    if (!menu_bench_reset()) return false;
    walk_go = menu_bench_go(ICASH_OP_ITEMS, &arg);
    answered = menu_bench_answered(walk_go);
    return walk_go != 0 && menu_bench_answer_blob(&answered, bench_page(rows, TWO_GROUPS)) == EVTEST_OK;
}

static void t_walking_posts_1(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 1);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, 0);
    CHECK_EQ_U64(test, menu_bench_menu()->wake_s, 1);
}

static void t_a_walking_tick_posts_1_from_its_second(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_I64(test, menu_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 1);
    CHECK_EQ_U64(test, menu_bench_menu()->tick_at_s, AT_S);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, AT_S);
    CHECK_EQ_U64(test, menu_bench_menu()->wake_s, 1);
}

static void t_the_last_slice_posts_nothing(ctest_t *test) {
    uint32_t ticks = 0;
    CHECK(test, walk_open(FULL_PAGE));
    while (menu_bench_menu()->walk.open != 0 && ticks < TICKS_MOST) {
        CHECK_EQ_I64(test, menu_bench_tick_at(AT_S + ticks), EVTEST_OK);
        ticks++;
    }
    CHECK_EQ_U64(test, ticks, 3);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
    CHECK(test, bench_find(ICASH_OUTCALL_RESULT, 0) != BENCH_NO_INDEX);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, menu_bench_menu()->wake_s, 0);
}

static void t_a_tick_with_no_walk_posts_nothing(ctest_t *test) {
    CHECK(test, menu_bench_reset());
    CHECK_EQ_I64(test, menu_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, bench_records(), 0);
    CHECK_EQ_U64(test, menu_bench_menu()->tick_at_s, AT_S);
}

static void t_a_one_slice_page_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(SHORT_PAGE));
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
    CHECK(test, bench_find(ICASH_OUTCALL_RESULT, 0) != BENCH_NO_INDEX);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_a_restart_ends_the_walk_and_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_I64(test, evtest_kit_start(menu_bench_kit(), 2, menu_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_menu()->walk.open, 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, menu_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, menu_bench_menu()->wake_s, 0);
}

static void t_a_walk_out_of_its_ranges_asks_no_wake(ctest_t *test) {
    static icash_parse_menu_menu menu;
    CHECK(test, walk_open(FULL_PAGE));
    memcpy(&menu, menu_bench_menu(), sizeof menu);
    menu.walk.phase = ICASH_WALK_PHASE_MAX + 1;
    menu.wake_s = 0;
    CHECK_EQ_I64(test, evtest_kit_preset(menu_bench_kit(), "icash.menu", &menu, sizeof menu), EVTEST_OK);
    menu_bench_clear();
    CHECK_EQ_I64(test, menu_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, bench_records(), 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, icash_parse_menu_need(menu_bench_menu(), 0).seconds, 0);
}

static void t_a_refusal_behind_a_pending_wake_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_U64(test, menu_bench_menu()->wake_s, 1);
    CHECK_EQ_I64(test, menu_bench_refused(menu_bench_menu()->current.low_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, bench_find(ICASH_PULL_AGAIN, 0) != BENCH_NO_INDEX);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, menu_bench_menu()->wake_s, 1);
}

static void t_the_need_is_1_while_walking_in_range_and_none_otherwise(ctest_t *test) {
    static icash_parse_menu_menu menu;
    memset(&menu, 0, sizeof menu);
    CHECK_EQ_U64(test, icash_parse_menu_need(&menu, INT64_MIN).seconds, 0);
    menu.walk.open = 1;
    CHECK_EQ_U64(test, icash_parse_menu_need(&menu, 0).seconds, 1);
    CHECK(test, !icash_parse_menu_need(&menu, 0).data_time);
    menu.walk.offset = ICASH_WALK_BYTES_MAX + 1u;
    CHECK_EQ_U64(test, icash_parse_menu_need(&menu, 0).seconds, 0);
    menu.walk.offset = 0;
    menu.walk.rows = ICASH_WALK_BYTES_MAX + 1u;
    CHECK_EQ_U64(test, icash_parse_menu_need(&menu, 0).seconds, 0);
    CHECK_EQ_U64(test, icash_parse_menu_need(NULL, 0).seconds, 0);
}

static void t_the_probe_names_the_menu_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(icash_parse_menu_clock_probe.selector, "icash.menu") == 0);
    CHECK_EQ_U64(test, icash_parse_menu_clock_probe.wake_offset, offsetof(icash_parse_menu_menu, wake_s));
    CHECK(test, icash_parse_menu_clock_probe.need == icash_parse_menu_need_view);
    CHECK_EQ_U64(test, icash_parse_menu_module.scratch_bytes, ICASH_PARSE_MENU_SCRATCH_BYTES);
}

CTEST_SUITE("icash_parse_menu_wake", {"walking_posts_1", t_walking_posts_1},
            {"a_walking_tick_posts_1_from_its_second", t_a_walking_tick_posts_1_from_its_second},
            {"the_last_slice_posts_nothing", t_the_last_slice_posts_nothing},
            {"a_tick_with_no_walk_posts_nothing", t_a_tick_with_no_walk_posts_nothing},
            {"a_one_slice_page_posts_nothing", t_a_one_slice_page_posts_nothing},
            {"a_restart_ends_the_walk_and_posts_nothing", t_a_restart_ends_the_walk_and_posts_nothing},
            {"a_walk_out_of_its_ranges_asks_no_wake", t_a_walk_out_of_its_ranges_asks_no_wake},
            {"a_refusal_behind_a_pending_wake_posts_nothing", t_a_refusal_behind_a_pending_wake_posts_nothing},
            {"the_need_is_1_while_walking_in_range_and_none_otherwise",
             t_the_need_is_1_while_walking_in_range_and_none_otherwise},
            {"the_probe_names_the_menu_and_its_wake", t_the_probe_names_the_menu_and_its_wake})
