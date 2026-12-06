#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

enum { ANSWER_BYTES = 24, ADD_BYTES = 24, WAITING_BYTES = 8, ASK_AMOUNT = 25 };

typedef struct answer_expect {
    int64_t total;
    uint32_t counter;
    uint32_t request;
    uint16_t outcome;
} answer_expect;

typedef struct book_expect {
    uint32_t request;
    bool forwarded;
    bool answered;
    uint32_t waiting;
} book_expect;

static void put_le(unsigned char *bytes, uint64_t value, uint32_t width) {
    for (uint32_t index = 0; index < width; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

static void check_answer(ctest_t *test, answer_expect expect) {
    unsigned char bytes[ANSWER_BYTES] = {0};
    put_le(bytes, (uint64_t)expect.total, 8);
    put_le(bytes + 8, expect.counter, 4);
    put_le(bytes + 12, expect.request, 4);
    put_le(bytes + 16, expect.outcome, 2);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof bytes, bytes}));
}

static void check_forward(ctest_t *test, uint32_t request, uint32_t counter) {
    unsigned char add[ADD_BYTES] = {0};
    unsigned char waiting[WAITING_BYTES] = {0};
    put_le(add, request, 8);
    put_le(add + 8, counter, 4);
    put_le(add + 12, ASK_AMOUNT, 4);
    put_le(waiting, request, 4);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 2);
    CHECK(test, evtest_output_is(desk_bench_get(), 0, &(evtest_expect){DESK_BENCH_FOREIGN_ADD, sizeof add, add}));
    CHECK(test, evtest_output_is(desk_bench_get(), 1, &(evtest_expect){DESK_WAITING, sizeof waiting, waiting}));
}

static void check_silence(ctest_t *test) {
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static uint64_t forward_seq;

static void remember_forward(void) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    if (evtest_output(desk_bench_get(), 0, &head, &payload) && head.kind == DESK_BENCH_FOREIGN_ADD) forward_seq = head.seq;
}

static const desk_book *book_of(book_expect expect) {
    static desk_book book;
    uint64_t bit = (uint64_t)1 << (expect.request % 64u);
    memset(&book, 0, sizeof book);
    if (expect.forwarded) book.forwarded[expect.request / 64u] |= bit;
    if (expect.forwarded) book.sent[expect.request] = forward_seq;
    if (expect.answered) book.answered[expect.request / 64u] |= bit;
    book.waiting = expect.waiting;
    return &book;
}

static void check_book(ctest_t *test, book_expect expect) {
    const desk_book *book = book_of(expect);
    CHECK(test, !expect.forwarded || forward_seq != 0);
    CHECK_EQ_MEM(test, desk_bench_book(), sizeof *book, book, sizeof *book);
}

static void ask_step(ctest_t *test, uint32_t request, uint32_t counter) {
    CHECK_EQ_I64(test, desk_bench_ask(request, counter, ASK_AMOUNT, ""), EVTEST_OK);
    remember_forward();
    CHECK_EQ_I64(test, desk_bench_fold_ask(request, false), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(desk_bench_kit()), EVTEST_OK);
}

static void added_step(ctest_t *test, uint32_t request, int64_t total, uint32_t counter) {
    CHECK_EQ_I64(test, desk_bench_added(request, total, counter, false), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(desk_bench_kit()), EVTEST_OK);
}

static void refused_step(ctest_t *test, uint32_t request, uint32_t counter, uint16_t reason) {
    CHECK_EQ_I64(test, desk_bench_refused(request, counter, reason, reason > COUNTS_REFUSED_UNKNOWN), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(desk_bench_kit()), EVTEST_OK);
}

static bool open_conversation_bench(void) {
    forward_seq = 0;
    return desk_bench_open();
}

static void t_a_duplicate_before_the_reply_does_not_close_the_conversation(ctest_t *test) {
    CHECK(test, open_conversation_bench());
    ask_step(test, 7, 3);
    check_forward(test, 7, 3);
    check_book(test, (book_expect){7, true, false, 1});
    ask_step(test, 7, 4);
    check_answer(test, (answer_expect){0, 4, 7, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){7, true, false, 1});
    added_step(test, 7, 42, 3);
    check_answer(test, (answer_expect){42, 3, 7, DESK_OUTCOME_ADDED});
    check_book(test, (book_expect){7, true, true, 0});
}

static void refusal_after_a_duplicate(ctest_t *test, uint16_t reason, uint16_t outcome) {
    CHECK(test, open_conversation_bench());
    ask_step(test, 8, 5);
    check_forward(test, 8, 5);
    ask_step(test, 8, 6);
    check_answer(test, (answer_expect){0, 6, 8, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){8, true, false, 1});
    refused_step(test, 8, 5, reason);
    check_answer(test, (answer_expect){0, 5, 8, outcome});
    check_book(test, (book_expect){8, true, true, 0});
}

static void t_a_duplicate_before_a_full_refusal_keeps_the_conversation_open(ctest_t *test) {
    refusal_after_a_duplicate(test, COUNTS_REFUSED_FULL, DESK_OUTCOME_FULL);
}

static void t_a_duplicate_before_an_unknown_counter_refusal_keeps_it_open(ctest_t *test) {
    refusal_after_a_duplicate(test, COUNTS_REFUSED_UNKNOWN, DESK_OUTCOME_UNKNOWN);
}

static void t_a_duplicate_before_a_refusal_of_an_unknown_reason_keeps_it_open(ctest_t *test) {
    refusal_after_a_duplicate(test, 99, DESK_OUTCOME_OTHER);
}

static void t_a_duplicate_after_the_reply_leaves_the_book_unchanged(ctest_t *test) {
    CHECK(test, open_conversation_bench());
    ask_step(test, 9, 2);
    added_step(test, 9, 10, 2);
    check_book(test, (book_expect){9, true, true, 0});
    ask_step(test, 9, 3);
    check_answer(test, (answer_expect){0, 3, 9, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){9, true, true, 0});
}

static void t_a_duplicate_of_a_rejected_ask_leaves_the_request_answered(ctest_t *test) {
    CHECK(test, open_conversation_bench());
    ask_step(test, 4, 1001);
    check_answer(test, (answer_expect){0, 1001, 4, DESK_OUTCOME_REJECTED});
    check_book(test, (book_expect){4, false, true, 0});
    ask_step(test, 4, 1001);
    check_answer(test, (answer_expect){0, 1001, 4, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){4, false, true, 0});
    ask_step(test, 4, 2);
    check_answer(test, (answer_expect){0, 2, 4, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){4, false, true, 0});
}

static void t_two_duplicates_before_the_reply_leave_the_conversation_open(ctest_t *test) {
    CHECK(test, open_conversation_bench());
    ask_step(test, 12, 1);
    check_forward(test, 12, 1);
    ask_step(test, 12, 2);
    check_answer(test, (answer_expect){0, 2, 12, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){12, true, false, 1});
    ask_step(test, 12, 3);
    check_answer(test, (answer_expect){0, 3, 12, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){12, true, false, 1});
    added_step(test, 12, -5, 1);
    check_answer(test, (answer_expect){-5, 1, 12, DESK_OUTCOME_ADDED});
    check_book(test, (book_expect){12, true, true, 0});
}

static void t_a_reply_then_a_duplicate_then_the_same_reply_is_answered_once(ctest_t *test) {
    CHECK(test, open_conversation_bench());
    ask_step(test, 20, 1);
    added_step(test, 20, 3, 1);
    check_answer(test, (answer_expect){3, 1, 20, DESK_OUTCOME_ADDED});
    check_book(test, (book_expect){20, true, true, 0});
    ask_step(test, 20, 1);
    check_answer(test, (answer_expect){0, 1, 20, DESK_OUTCOME_DUPLICATE});
    check_book(test, (book_expect){20, true, true, 0});
    added_step(test, 20, 3, 1);
    check_silence(test);
    check_book(test, (book_expect){20, true, true, 0});
}

static void t_a_stored_duplicate_answer_for_an_unseen_request_changes_nothing(ctest_t *test) {
    CHECK(test, open_conversation_bench());
    CHECK_EQ_I64(test, desk_bench_fold_answer(50, DESK_OUTCOME_DUPLICATE, true), EVTEST_OK);
    check_book(test, (book_expect){50, false, false, 0});
    ask_step(test, 50, 2);
    check_forward(test, 50, 2);
    check_book(test, (book_expect){50, true, false, 1});
    added_step(test, 50, 8, 2);
    check_answer(test, (answer_expect){8, 2, 50, DESK_OUTCOME_ADDED});
    check_book(test, (book_expect){50, true, true, 0});
}

CTEST_SUITE("desk_conversation",
            {"a_duplicate_before_the_reply_does_not_close_the_conversation",
             t_a_duplicate_before_the_reply_does_not_close_the_conversation},
            {"a_duplicate_before_a_full_refusal_keeps_the_conversation_open",
             t_a_duplicate_before_a_full_refusal_keeps_the_conversation_open},
            {"a_duplicate_before_an_unknown_counter_refusal_keeps_it_open",
             t_a_duplicate_before_an_unknown_counter_refusal_keeps_it_open},
            {"a_duplicate_before_a_refusal_of_an_unknown_reason_keeps_it_open",
             t_a_duplicate_before_a_refusal_of_an_unknown_reason_keeps_it_open},
            {"a_duplicate_after_the_reply_leaves_the_book_unchanged",
             t_a_duplicate_after_the_reply_leaves_the_book_unchanged},
            {"a_duplicate_of_a_rejected_ask_leaves_the_request_answered",
             t_a_duplicate_of_a_rejected_ask_leaves_the_request_answered},
            {"two_duplicates_before_the_reply_leave_the_conversation_open",
             t_two_duplicates_before_the_reply_leave_the_conversation_open},
            {"a_reply_then_a_duplicate_then_the_same_reply_is_answered_once",
             t_a_reply_then_a_duplicate_then_the_same_reply_is_answered_once},
            {"a_stored_duplicate_answer_for_an_unseen_request_changes_nothing",
             t_a_stored_duplicate_answer_for_an_unseen_request_changes_nothing})
