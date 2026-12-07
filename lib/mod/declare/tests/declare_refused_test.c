#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/tests/declare_bench.h"

enum { WAIT_TICKS = 60, TOOLS = 3 };

static declare_progress before;

static void check_refused_alone(ctest_t *test) {
    ev_head head;
    CHECK_EQ_U64(test, declare_bench_outputs(), 1);
    CHECK(test, evtest_output(&declare_bench_kit()->bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    uint64_t seq = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(0, &row, &seq));
    CHECK(test, bench_silent(WAIT_TICKS));
    memcpy(&before, bench_progress(), sizeof before);
    bench_refuse(true);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seq, seq);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->current, 1);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->seen, 0);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->left_s, 0);
    CHECK_EQ_U64(test, before.rows[0].left_s, 1);
    bench_refuse(false);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, 0));
}

static void t_a_refused_start_is_followed_by_the_rows_at_the_next_tick(ctest_t *test) {
    CHECK(test, declare_bench_open(BENCH_SMALL, bench_own()));
    bench_refuse(true);
    CHECK_EQ_I64(test, declare_bench_start(1), EVTEST_REFUSED);
    check_refused_alone(test);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->sent, 0);
    bench_refuse(false);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), TOOLS);
}

static void t_a_refusal_routed_back_is_answered(ctest_t *test) {
    uint64_t seq = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(1, &row, &seq));
    CHECK_EQ_I64(test, declare_bench_refused(seq, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->refused, 1);
    CHECK_EQ_I64(test, declare_bench_tick(0, bench_time() + BENCH_SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sent(), 1);
    CHECK(test, bench_row_matches(0, DECLARE_TOOL, 1));
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 1)->refused, 0);
    CHECK(test, bench_silent(30));
}

static void t_the_book_remembers_the_seq_of_its_own_declare_row(ctest_t *test) {
    uint64_t seq = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_FRONT));
    for (uint32_t nth = 0; nth < 6; nth++) {
        CHECK(test, bench_sent_row(nth, &row, &seq));
        CHECK(test, seq != 0u);
        CHECK_EQ_U64(test, bench_wait(row.row_kind, row.row)->seq, seq);
    }
}

static void t_a_refusal_of_another_step_marks_nothing(ctest_t *test) {
    uint64_t seq = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(0, &row, &seq));
    memcpy(&before, bench_progress(), sizeof before);
    CHECK_EQ_I64(test, declare_bench_refused(0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_refused(seq + 1000u, 1), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_refused(UINT64_MAX, 1), EVTEST_OK);
    CHECK(test, bench_same_progress(&before));
    CHECK(test, bench_silent(1));
}

static void t_a_refusal_after_the_verdict_marks_nothing(ctest_t *test) {
    uint64_t seq = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(2, &row, &seq));
    CHECK_EQ_I64(test, bench_verdict(DECLARE_TOOL, 2, ENDPOINTS_ACCEPTED), EVTEST_OK);
    memcpy(&before, bench_progress(), sizeof before);
    CHECK_EQ_I64(test, declare_bench_refused(seq, 1), EVTEST_OK);
    CHECK(test, bench_same_progress(&before));
}

static void t_a_refusal_before_a_start_marks_nothing_after_it(ctest_t *test) {
    uint64_t seq = 0;
    declare_row row;
    CHECK(test, bench_begin(BENCH_SMALL));
    CHECK(test, bench_sent_row(0, &row, &seq));
    CHECK_EQ_I64(test, declare_bench_start(2), EVTEST_OK);
    CHECK_EQ_I64(test, declare_bench_refused(seq, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_wait(DECLARE_TOOL, 0)->refused, 0);
}

CTEST_SUITE("declare_refused",
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_start_is_followed_by_the_rows_at_the_next_tick", t_a_refused_start_is_followed_by_the_rows_at_the_next_tick},
            {"a_refusal_routed_back_is_answered", t_a_refusal_routed_back_is_answered},
            {"the_book_remembers_the_seq_of_its_own_declare_row", t_the_book_remembers_the_seq_of_its_own_declare_row},
            {"a_refusal_of_another_step_marks_nothing", t_a_refusal_of_another_step_marks_nothing},
            {"a_refusal_after_the_verdict_marks_nothing", t_a_refusal_after_the_verdict_marks_nothing},
            {"a_refusal_before_a_start_marks_nothing_after_it", t_a_refusal_before_a_start_marks_nothing_after_it})
