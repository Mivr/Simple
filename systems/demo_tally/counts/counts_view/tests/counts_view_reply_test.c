#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_view/tests/counts_view_bench.h"

static view_bench_book book;

static void t_one_reply_per_answer(ctest_t *test) {
    CHECK(test, counts_view_bench_open());
    for (uint32_t outcome = 1; outcome <= COUNTS_OUTCOME_BROKEN; outcome++) {
        counts_answered answered = counts_view_bench_answered((uint8_t)outcome, 3, 12, 5);
        CHECK_EQ_I64(test, counts_view_bench_deliver(&answered, "", false), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(counts_view_bench_get()), 1);
    }
}

static void t_a_direct_answer_reserves_and_commits_one_reply(ctest_t *test) {
    counts_answered answered = counts_view_bench_answered(COUNTS_OUTCOME_SHOWN, 3, 12, 0);
    counts_view_bench_direct(&answered, "", 0, &book);
    CHECK_EQ_U64(test, book.reserves, 1);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_kind, COUNTS_CALL_REPLY);
}

static void t_a_reply_for_the_longest_text_is_reserved_whole(ctest_t *test) {
    static char text[VIEW_BENCH_TEXT_MAX];
    counts_answered answered = counts_view_bench_answered(COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0);
    memset(text, 'x', sizeof text);
    answered.text_bytes = sizeof text;
    counts_view_bench_direct(&answered, text, sizeof text, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK_EQ_U64(test, book.reserved_bytes, 16 + 3 + 4 + sizeof text);
}

static bool conn_is_named(uint64_t conn) {
    counts_answered answered = counts_view_bench_answered(COUNTS_OUTCOME_SHOWN, 3, 12, 0);
    view_bench_reply reply = {.conn = conn, .is_error = false, .text = "Counter 3 is 12.\n"};
    answered.call.ticket.conn = conn;
    if (counts_view_bench_deliver(&answered, "", false) != EVTEST_OK) return false;
    return counts_view_bench_only_reply(&reply);
}

static void t_the_reply_names_the_calls_conn(ctest_t *test) {
    CHECK(test, counts_view_bench_open());
    CHECK(test, conn_is_named(0));
    CHECK(test, conn_is_named(1));
    CHECK(test, conn_is_named(0x1122334455667788u));
    CHECK(test, conn_is_named(UINT64_MAX));
}

static void t_the_conn_of_a_refusal_and_of_a_broken_answer_is_named_too(ctest_t *test) {
    counts_answered refused = counts_view_bench_answered(COUNTS_OUTCOME_BAD_ARGUMENTS, 0, 0, 0);
    counts_answered broken = counts_view_bench_answered(COUNTS_OUTCOME_BROKEN, 0, 0, 0);
    view_bench_reply refusal = {.conn = UINT64_MAX - 3, .is_error = true, .text = "counter is required"};
    view_bench_reply refusal_of_broken = {.conn = 99, .is_error = true,
                                          .text = "Refused: the counter could not be read or changed.\n"};
    refused.call.ticket.conn = refusal.conn;
    broken.call.ticket.conn = refusal_of_broken.conn;
    CHECK(test, counts_view_bench_open());
    CHECK_EQ_I64(test, counts_view_bench_deliver(&refused, refusal.text, false), EVTEST_OK);
    CHECK(test, counts_view_bench_only_reply(&refusal));
    CHECK_EQ_I64(test, counts_view_bench_deliver(&broken, "", false), EVTEST_OK);
    CHECK(test, counts_view_bench_only_reply(&refusal_of_broken));
}

CTEST_SUITE("counts_view_reply",
            {"one_reply_per_answer", t_one_reply_per_answer},
            {"a_direct_answer_reserves_and_commits_one_reply", t_a_direct_answer_reserves_and_commits_one_reply},
            {"a_reply_for_the_longest_text_is_reserved_whole", t_a_reply_for_the_longest_text_is_reserved_whole},
            {"the_reply_names_the_calls_conn", t_the_reply_names_the_calls_conn},
            {"the_conn_of_a_refusal_and_of_a_broken_answer_is_named_too",
             t_the_conn_of_a_refusal_and_of_a_broken_answer_is_named_too})
