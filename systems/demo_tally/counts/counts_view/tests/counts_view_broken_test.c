#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_view/tests/counts_view_bench.h"

static view_bench_book book;

static const char *const broken_text = "Refused: the counter could not be read or changed.\n";

static bool broken_after_stored(uint32_t outcome) {
    counts_answered answered = counts_view_bench_answered((uint8_t)outcome, 7, 42, 3);
    view_bench_reply reply = {.conn = answered.call.ticket.conn, .is_error = true, .text = broken_text};
    if (counts_view_bench_deliver(&answered, "", true) != EVTEST_OK) return false;
    return counts_view_bench_only_reply(&reply);
}

static void t_an_unknown_outcome_is_broken(ctest_t *test) {
    CHECK(test, counts_view_bench_open());
    CHECK(test, broken_after_stored(0));
    for (uint32_t outcome = COUNTS_OUTCOME_BROKEN + 1; outcome <= UINT8_MAX; outcome++) CHECK(test, broken_after_stored(outcome));
}

static void t_an_unknown_outcome_with_a_text_is_broken_too(ctest_t *test) {
    counts_answered answered = counts_view_bench_answered(9, 7, 42, 3);
    view_bench_reply reply = {.conn = answered.call.ticket.conn, .is_error = true, .text = broken_text};
    CHECK(test, counts_view_bench_open());
    CHECK_EQ_I64(test, counts_view_bench_deliver(&answered, "counter is required", true), EVTEST_OK);
    CHECK(test, counts_view_bench_only_reply(&reply));
}

static bool direct_is_broken(uint8_t outcome, const char *tail, uint16_t text_bytes) {
    counts_answered answered = counts_view_bench_answered(outcome, 3, 12, 5);
    view_bench_reply reply = {.conn = answered.call.ticket.conn, .is_error = true, .text = broken_text};
    answered.text_bytes = text_bytes;
    counts_view_bench_direct(&answered, tail, (uint32_t)strlen(tail), &book);
    if (book.reserved_kind != COUNTS_CALL_REPLY || book.commits != 1u) return false;
    return view_bench_payload_is(book.bytes, book.reserved_bytes, &reply);
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_BAD_ARGUMENTS, "counter is required", 18));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_BAD_ARGUMENTS, "counter is required", 20));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_BAD_ARGUMENTS, "counter is required", 0));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_BAD_ARGUMENTS, "", 1));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_BAD_ARGUMENTS, "", UINT16_MAX));
}

static void t_a_text_length_unlike_the_tail_is_broken_for_every_outcome(ctest_t *test) {
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_ADDED, "abc", 2));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_ADDED, "", 3));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_SHOWN, "abc", 0));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_FULL, "abc", 4));
    CHECK(test, direct_is_broken(COUNTS_OUTCOME_BROKEN, "abc", 0));
}

static void t_a_broken_answer_renders_the_refusal_and_never_the_numbers(ctest_t *test) {
    CHECK(test, counts_view_bench_open());
    CHECK(test, broken_after_stored(COUNTS_OUTCOME_BROKEN));
}

CTEST_SUITE("counts_view_broken",
            {"an_unknown_outcome_is_broken", t_an_unknown_outcome_is_broken},
            {"an_unknown_outcome_with_a_text_is_broken_too", t_an_unknown_outcome_with_a_text_is_broken_too},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_text_length_unlike_the_tail_is_broken_for_every_outcome",
             t_a_text_length_unlike_the_tail_is_broken_for_every_outcome},
            {"a_broken_answer_renders_the_refusal_and_never_the_numbers",
             t_a_broken_answer_renders_the_refusal_and_never_the_numbers})
