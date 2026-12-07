#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum { FULL_PAGE = 100, LONGEST_WALK = 832, FIRST_ID = 201, ANSWER_AFTER_S = 20, LOST_AFTER_S = 35 };

static bool tick_at(int64_t now_s) {
    receipts_bench_at(now_s);
    return receipts_bench_tick() == EVTEST_OK;
}

static bool sent_go(uint64_t *go_seq) {
    icash_arg arg = receipts_bench_arg();
    uint32_t index;
    if (!bench_reset_queued() || receipts_bench_want(ICASH_OP_OPEN, &arg) != EVTEST_OK || !tick_at(BENCH_NOW + 1)) return false;
    index = receipts_bench_find(ICASH_OUTCALL_GO, 0);
    if (index == BENCH_NO_INDEX) return false;
    *go_seq = bench_record_at(index)->seq;
    return true;
}

static bool quiet_until(int64_t until_s) {
    bool quiet = true;
    for (int64_t now_s = BENCH_NOW + 2; now_s < until_s; now_s++) quiet = tick_at(now_s) && quiet;
    return quiet && receipts_bench_find(ICASH_OUTCALL_DONE, 0) == BENCH_NO_INDEX;
}

static int64_t done_at(int64_t from_s) {
    for (int64_t now_s = from_s; now_s <= BENCH_NOW + 1 + LOST_AFTER_S + 2; now_s++) {
        if (receipts_bench_find(ICASH_OUTCALL_DONE, 0) != BENCH_NO_INDEX) return now_s - 1;
        if (!tick_at(now_s)) return -1;
    }
    return -1;
}

static int64_t answered_after_most(uint32_t rows, outcall_done *done) {
    int64_t answered_s = BENCH_NOW + 1 + ANSWER_AFTER_S, ended_s;
    char total[16];
    uint64_t go_seq = 0;
    outcall_answered answered;
    snprintf(total, sizeof total, "%u", (unsigned)rows);
    if (!sent_go(&go_seq) || !quiet_until(answered_s)) return -1;
    receipts_bench_at(answered_s);
    answered = receipts_bench_answered(go_seq);
    if (receipts_bench_answer_blob(&answered, bench_open_page(FIRST_ID, rows, total)) != EVTEST_OK) return -1;
    ended_s = done_at(answered_s + 1);
    if (ended_s < 0 || !receipts_bench_output(ICASH_OUTCALL_DONE, done, sizeof *done)) return -1;
    if (receipts_bench_find(ICASH_OUTCALL_DONE, 1) != BENCH_NO_INDEX) return -1;
    return ended_s - answered_s;
}

static void t_the_longest_page_ends_before_the_queue_counts_it_lost(ctest_t *test) {
    outcall_done done;
    int64_t took_s = answered_after_most(FULL_PAGE, &done);
    CHECK_EQ_I64(test, took_s, 1);
    CHECK(test, BENCH_NOW + 1 + ANSWER_AFTER_S + took_s < BENCH_NOW + 1 + LOST_AFTER_S);
    CHECK_EQ_U64(test, done.outcome, OUTCALL_OUTCOME_OK);
}

static void t_the_longest_walk_ends_before_the_queue_counts_it_lost(ctest_t *test) {
    outcall_done done;
    int64_t took_s = answered_after_most(LONGEST_WALK, &done);
    CHECK_EQ_I64(test, took_s, ICASH_PARSE_RECEIPTS_SLICES_MAX - 1);
    CHECK(test, BENCH_NOW + 1 + ANSWER_AFTER_S + took_s < BENCH_NOW + 1 + LOST_AFTER_S);
    CHECK_EQ_U64(test, done.outcome, OUTCALL_OUTCOME_OK);
}

CTEST_SUITE("icash_parse_receipts_queue",
            {"the_longest_page_ends_before_the_queue_counts_it_lost",
             t_the_longest_page_ends_before_the_queue_counts_it_lost},
            {"the_longest_walk_ends_before_the_queue_counts_it_lost",
             t_the_longest_walk_ends_before_the_queue_counts_it_lost})
