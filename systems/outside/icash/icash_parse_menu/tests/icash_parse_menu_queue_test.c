#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { FULL_PAGE = 100, ANSWER_AFTER_S = 20, LOST_AFTER_S = 35 };

static bool tick_at(int64_t now_s) {
    menu_bench_at(now_s);
    return menu_bench_tick() == EVTEST_OK;
}

static bool sent_go(uint64_t *go_seq) {
    icash_arg arg = menu_bench_arg();
    uint32_t index;
    if (!menu_bench_reset_queued() || menu_bench_want(ICASH_OP_ITEMS, &arg) != EVTEST_OK || !tick_at(BENCH_NOW + 1)) return false;
    index = bench_find(ICASH_OUTCALL_GO, 0);
    if (index == BENCH_NO_INDEX) return false;
    *go_seq = menu_bench_record_at(index)->seq;
    return true;
}

static bool quiet_until(int64_t until_s) {
    bool quiet = true;
    for (int64_t now_s = BENCH_NOW + 2; now_s < until_s; now_s++) quiet = tick_at(now_s) && quiet;
    return quiet && bench_find(ICASH_OUTCALL_DONE, 0) == BENCH_NO_INDEX;
}

static int64_t done_at(int64_t from_s) {
    for (int64_t now_s = from_s; now_s <= BENCH_NOW + 1 + LOST_AFTER_S + 2; now_s++) {
        if (bench_find(ICASH_OUTCALL_DONE, 0) != BENCH_NO_INDEX) return now_s - 1;
        if (!tick_at(now_s)) return -1;
    }
    return -1;
}

static void t_the_longest_page_ends_before_the_queue_counts_it_lost(ctest_t *test) {
    int64_t answered_s = BENCH_NOW + 1 + ANSWER_AFTER_S;
    uint64_t go_seq = 0;
    outcall_answered answered;
    outcall_done done;
    int64_t ended_s;
    CHECK(test, sent_go(&go_seq));
    CHECK(test, quiet_until(answered_s));
    menu_bench_at(answered_s);
    answered = menu_bench_answered(go_seq);
    CHECK_EQ_U64(test, menu_bench_answer_blob(&answered, bench_page(FULL_PAGE, POS_ITEM_GROUPS)), EVTEST_OK);
    ended_s = done_at(answered_s + 1);
    CHECK(test, ended_s > 0);
    CHECK(test, ended_s < BENCH_NOW + 1 + LOST_AFTER_S);
    CHECK_EQ_U64(test, (uint64_t)(ended_s - answered_s), 6);
    CHECK(test, menu_bench_output(ICASH_OUTCALL_DONE, &done, sizeof done));
    CHECK_EQ_U64(test, done.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, bench_find(ICASH_OUTCALL_DONE, 1), BENCH_NO_INDEX);
}

CTEST_SUITE("icash_parse_menu_queue",
            {"the_longest_page_ends_before_the_queue_counts_it_lost",
             t_the_longest_page_ends_before_the_queue_counts_it_lost})
