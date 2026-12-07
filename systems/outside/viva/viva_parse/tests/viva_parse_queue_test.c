#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { ANSWER_AFTER_S = 20, LOST_AFTER_S = 35, PAGE_TICKS = VIVA_PARSE_SLICES_MAX - 1 };

static bool tick_at(int64_t now_s) {
    viva_parse_bench_at(now_s - 1);
    return viva_parse_bench_tick() == EVTEST_OK;
}

static bool sent_go(uint64_t *go_seq) {
    viva_arg arg = viva_parse_bench_arg();
    arg.page = 1;
    if (!bench_open_queued() || bench_want(VIVA_OP_ACCOUNT_TXNS, &arg) != EVTEST_OK || !tick_at(BENCH_NOW + 1)) {
        return false;
    }
    return viva_parse_bench_record(VIVA_OUTCALL_GO, 0, NULL, go_seq) != NULL;
}

static bool quiet_until(int64_t until_s) {
    bool quiet = true;
    for (int64_t now_s = BENCH_NOW + 2; now_s < until_s; now_s++) quiet = tick_at(now_s) && quiet;
    return quiet && viva_parse_bench_count(VIVA_OUTCALL_DONE) == 0;
}

static int64_t done_at(int64_t from_s) {
    for (int64_t now_s = from_s; now_s <= BENCH_NOW + 1 + LOST_AFTER_S + 2; now_s++) {
        if (viva_parse_bench_count(VIVA_OUTCALL_DONE) != 0) return now_s - 1;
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
    viva_parse_bench_at(answered_s);
    answered = bench_answered_of(200);
    answered.go_seq = go_seq;
    answered.in_blob = 1;
    CHECK_EQ_U64(test, viva_parse_bench_answered(&answered, fx_txn_page(VIVA_PARSE_ROWS_MAX)), EVTEST_OK);
    ended_s = done_at(answered_s + 1);
    CHECK(test, ended_s > 0);
    CHECK(test, ended_s < BENCH_NOW + 1 + LOST_AFTER_S);
    CHECK_EQ_U64(test, (uint64_t)(ended_s - answered_s), PAGE_TICKS);
    CHECK(test, bench_take(VIVA_OUTCALL_DONE, 0, &done, sizeof done));
    CHECK_EQ_U64(test, done.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.commands, VIVA_PARSE_ROWS_MAX);
    CHECK_EQ_U64(test, viva_parse_bench_count(VIVA_OUTCALL_DONE), 1);
}

CTEST_SUITE("viva_parse_queue",
            {"the_longest_page_ends_before_the_queue_counts_it_lost",
             t_the_longest_page_ends_before_the_queue_counts_it_lost})
