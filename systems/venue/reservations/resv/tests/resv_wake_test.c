#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static const bench_texts called = {{NULL, NULL, NULL, NULL, "Guest called"}};

static bool open_night(void) {
    if (!resv_bench_open()) return false;
    for (unsigned resv = 1; resv <= 4; resv++) {
        if (bench_seed_row(resv, 1, "booth-1") != 1) return false;
    }
    return true;
}

static uint32_t ask_cancel(unsigned resv, const bench_texts *texts) {
    resv_request request = bench_cancel(resv);
    return bench_ask(&request, texts);
}

static uint32_t wakes(void) {
    return evtest_wake_count(&resv_bench_kit()->bench);
}

static void t_an_incomplete_change_posts_1(ctest_t *test) {
    CHECK(test, open_night());
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 0);
    CHECK_EQ_U64(test, ask_cancel(1, NULL), 1);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 1);
    CHECK_EQ_U64(test, ask_cancel(2, NULL), 2);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 1);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, open_night());
    CHECK_EQ_I64(test, evtest_kit_start(resv_bench_kit(), 1, bench_time_us(BENCH_NOW)), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, ask_cancel(1, NULL), 1);
    CHECK_EQ_I64(test, evtest_kit_start(resv_bench_kit(), 2, bench_time_us(BENCH_NOW)), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 1);
}

static void t_a_tick_posts_1_while_incomplete_changes_remain(ctest_t *test) {
    CHECK(test, open_night());
    for (unsigned resv = 1; resv <= 3; resv++) CHECK_EQ_U64(test, ask_cancel(resv, NULL), resv);
    CHECK_EQ_U64(test, resv_bench_tick(), 2);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 1);
    CHECK_EQ_U64(test, resv_bench_tick(), 1);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 0);
}

static void t_a_complete_change_leaves_no_need_for_the_tick(ctest_t *test) {
    CHECK(test, open_night());
    CHECK_EQ_U64(test, ask_cancel(1, &called), 1);
    CHECK_EQ_U64(test, resv_bench_tick(), 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, resv_bench_book()->wake_s, 0);
}

CTEST_SUITE("resv_wake", {"an_incomplete_change_posts_1", t_an_incomplete_change_posts_1},
            {"started_posts_need", t_started_posts_need},
            {"a_tick_posts_1_while_incomplete_changes_remain", t_a_tick_posts_1_while_incomplete_changes_remain},
            {"a_complete_change_leaves_no_need_for_the_tick", t_a_complete_change_leaves_no_need_for_the_tick})
