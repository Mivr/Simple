#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum { AT_S = 7000, FULL_PAGE = 100, LONG_PAGE = 200, SHORT_PAGE = 5, FIRST_ID = 201, TICKS_MOST = ICASH_PARSE_RECEIPTS_SLICES_MAX + 2 };

static evtest_wake_record seen;
static uint64_t walk_go;

static uint32_t wakes(void) {
    uint32_t count = evtest_wake_count(&receipts_bench_kit()->bench);
    memset(&seen, 0, sizeof seen);
    if (count > 0) (void)evtest_wake(&receipts_bench_kit()->bench, 0, &seen);
    return count;
}

static bool walk_open(uint32_t rows) {
    icash_arg arg = receipts_bench_arg();
    outcall_answered answered;
    char total[16];
    if (!receipts_bench_reset()) return false;
    snprintf(total, sizeof total, "%u", (unsigned)rows);
    walk_go = receipts_bench_go(ICASH_OP_OPEN, &arg);
    answered = receipts_bench_answered(walk_go);
    return walk_go != 0 && receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, rows, total)) == EVTEST_OK;
}

static void t_walking_posts_1(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 1);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, 0);
    CHECK_EQ_U64(test, bench_receipts()->wake_s, 1);
}

static void t_a_walking_tick_posts_1_from_its_second(ctest_t *test) {
    CHECK(test, walk_open(LONG_PAGE));
    CHECK_EQ_I64(test, receipts_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 1);
    CHECK_EQ_U64(test, bench_receipts()->tick_at_s, AT_S);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, AT_S);
    CHECK_EQ_U64(test, bench_receipts()->wake_s, 1);
}

static void t_the_last_slice_posts_nothing(ctest_t *test) {
    uint32_t ticks = 0;
    CHECK(test, walk_open(LONG_PAGE));
    while (bench_receipts()->walk.open != 0 && ticks < TICKS_MOST) {
        CHECK_EQ_I64(test, receipts_bench_tick_at(AT_S + ticks), EVTEST_OK);
        ticks++;
    }
    CHECK_EQ_U64(test, ticks, 3);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
    CHECK(test, receipts_bench_find(ICASH_OUTCALL_RESULT, 0) != BENCH_NO_INDEX);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, bench_receipts()->wake_s, 0);
}

static void t_a_tick_with_no_walk_posts_nothing(ctest_t *test) {
    CHECK(test, receipts_bench_reset());
    CHECK_EQ_I64(test, receipts_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    CHECK_EQ_U64(test, bench_receipts()->tick_at_s, AT_S);
}

static void t_a_one_slice_page_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(SHORT_PAGE));
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
    CHECK(test, receipts_bench_find(ICASH_OUTCALL_RESULT, 0) != BENCH_NO_INDEX);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_a_restart_ends_the_walk_and_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_I64(test, evtest_kit_start(receipts_bench_kit(), 2, receipts_bench_now() * 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, bench_receipts()->walk.open, 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, receipts_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, bench_receipts()->wake_s, 0);
}

static void t_a_walk_out_of_its_ranges_asks_no_wake(ctest_t *test) {
    static icash_parse_receipts_receipts receipts;
    CHECK(test, walk_open(FULL_PAGE));
    memcpy(&receipts, bench_receipts(), sizeof receipts);
    receipts.walk.phase = ICASH_WALK_PHASE_MAX + 1;
    receipts.wake_s = 0;
    CHECK_EQ_I64(test, evtest_kit_preset(receipts_bench_kit(), "icash.receipts", &receipts, sizeof receipts), EVTEST_OK);
    receipts_bench_clear();
    CHECK_EQ_I64(test, receipts_bench_tick_at(AT_S), EVTEST_OK);
    CHECK_EQ_U64(test, receipts_bench_records(), 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, icash_parse_receipts_need(bench_receipts(), 0).seconds, 0);
}

static void t_a_refusal_behind_a_pending_wake_posts_nothing(ctest_t *test) {
    CHECK(test, walk_open(FULL_PAGE));
    CHECK_EQ_U64(test, bench_receipts()->wake_s, 1);
    CHECK_EQ_I64(test, receipts_bench_refused(bench_receipts()->current.low_seq, BENCH_SYSTEM), EVTEST_OK);
    CHECK(test, receipts_bench_find(ICASH_PULL_AGAIN, 0) != BENCH_NO_INDEX);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, bench_receipts()->wake_s, 1);
}

static void t_the_need_is_1_while_walking_in_range_and_none_otherwise(ctest_t *test) {
    static icash_parse_receipts_receipts receipts;
    memset(&receipts, 0, sizeof receipts);
    CHECK_EQ_U64(test, icash_parse_receipts_need(&receipts, INT64_MIN).seconds, 0);
    receipts.walk.open = 1;
    CHECK_EQ_U64(test, icash_parse_receipts_need(&receipts, 0).seconds, 1);
    CHECK(test, !icash_parse_receipts_need(&receipts, 0).data_time);
    receipts.walk.offset = ICASH_WALK_BYTES_MAX + 1u;
    CHECK_EQ_U64(test, icash_parse_receipts_need(&receipts, 0).seconds, 0);
    receipts.walk.offset = 0;
    receipts.walk.rows = ICASH_WALK_BYTES_MAX + 1u;
    CHECK_EQ_U64(test, icash_parse_receipts_need(&receipts, 0).seconds, 0);
    CHECK_EQ_U64(test, icash_parse_receipts_need(NULL, 0).seconds, 0);
}

static void t_the_probe_names_the_receipts_and_their_wake(ctest_t *test) {
    CHECK(test, strcmp(icash_parse_receipts_clock_probe.selector, "icash.receipts") == 0);
    CHECK_EQ_U64(test, icash_parse_receipts_clock_probe.wake_offset, offsetof(icash_parse_receipts_receipts, wake_s));
    CHECK(test, icash_parse_receipts_clock_probe.need == icash_parse_receipts_need_view);
    CHECK_EQ_U64(test, icash_parse_receipts_module.scratch_bytes, ICASH_PARSE_RECEIPTS_SCRATCH_BYTES);
}

CTEST_SUITE("icash_parse_receipts_wake", {"walking_posts_1", t_walking_posts_1},
            {"a_walking_tick_posts_1_from_its_second", t_a_walking_tick_posts_1_from_its_second},
            {"the_last_slice_posts_nothing", t_the_last_slice_posts_nothing},
            {"a_tick_with_no_walk_posts_nothing", t_a_tick_with_no_walk_posts_nothing},
            {"a_one_slice_page_posts_nothing", t_a_one_slice_page_posts_nothing},
            {"a_restart_ends_the_walk_and_posts_nothing", t_a_restart_ends_the_walk_and_posts_nothing},
            {"a_walk_out_of_its_ranges_asks_no_wake", t_a_walk_out_of_its_ranges_asks_no_wake},
            {"a_refusal_behind_a_pending_wake_posts_nothing", t_a_refusal_behind_a_pending_wake_posts_nothing},
            {"the_need_is_1_while_walking_in_range_and_none_otherwise",
             t_the_need_is_1_while_walking_in_range_and_none_otherwise},
            {"the_probe_names_the_receipts_and_their_wake", t_the_probe_names_the_receipts_and_their_wake})
