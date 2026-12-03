#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

static counts_members_state direct_state;

static evtest_rc fold(uint32_t person, const char *email) {
    return members_bench_fold_known(person, email, (uint32_t)strlen(email), true);
}

static void check_book(ctest_t *test, uint32_t count, uint32_t ignored) {
    const counts_members_book *book = members_bench_book_state();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_U64(test, book->count, count);
    CHECK_EQ_U64(test, book->ignored, ignored);
}

static void t_a_known_of_another_person_number_is_ignored(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, fold(5, "first@example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, fold(0, "first@example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, fold(UINT32_MAX, "first@example.test"), EVTEST_OK);
    check_book(test, 0, 3);
    CHECK_EQ_I64(test, fold(1, "first@example.test"), EVTEST_OK);
    check_book(test, 1, 3);
    CHECK_EQ_I64(test, fold(1, "second@example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, fold(3, "second@example.test"), EVTEST_OK);
    check_book(test, 1, 5);
    CHECK_EQ_I64(test, fold(2, "second@example.test"), EVTEST_OK);
    check_book(test, 2, 5);
}

static void t_a_known_of_a_held_email_changes_nothing_or_is_ignored(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, fold(1, "first@example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, fold(1, "FIRST@example.test"), EVTEST_OK);
    check_book(test, 1, 0);
    CHECK_EQ_I64(test, fold(2, "first@example.test"), EVTEST_OK);
    check_book(test, 1, 1);
    CHECK_EQ_I64(test, fold(2, "first@example.test"), EVTEST_OK);
    check_book(test, 1, 2);
}

static void t_a_known_with_an_email_not_well_formed_is_ignored(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, fold(1, "no-sign.example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, fold(1, "two@@example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, members_bench_fold_known(1, NULL, 0, true), EVTEST_OK);
    check_book(test, 0, 3);
}

static void t_a_known_past_the_sixty_fourth_member_is_ignored(ctest_t *test) {
    char email[24];
    CHECK(test, members_bench_open());
    for (uint32_t index = 1; index <= COUNTS_MEMBERS_MAX; index++) {
        (void)snprintf(email, sizeof email, "member%u@example.test", index);
        CHECK_EQ_I64(test, fold(index, email), EVTEST_OK);
    }
    check_book(test, COUNTS_MEMBERS_MAX, 0);
    CHECK_EQ_I64(test, fold(65, "member65@example.test"), EVTEST_OK);
    check_book(test, COUNTS_MEMBERS_MAX, 1);
}

static void t_the_ignored_count_saturates(ctest_t *test) {
    static counts_members_book book;
    memset(&book, 0, sizeof book);
    book.ignored = UINT32_MAX;
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, evtest_kit_preset(members_bench_kit(), "counts.members", &book, sizeof book), EVTEST_OK);
    CHECK_EQ_I64(test, fold(9, "first@example.test"), EVTEST_OK);
    check_book(test, 0, UINT32_MAX);
}

static void t_a_count_past_the_book_is_full_and_never_indexed(ctest_t *test) {
    static counts_members_book book;
    memset(&book, 0, sizeof book);
    book.count = UINT32_MAX;
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, evtest_kit_preset(members_bench_kit(), "counts.members", &book, sizeof book), EVTEST_OK);
    CHECK_EQ_I64(test, fold(0, "first@example.test"), EVTEST_OK);
    check_book(test, UINT32_MAX, 1);
    CHECK_EQ_I64(test, members_bench_ask("first@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_refused("first@example.test", 18, CALLER_FULL));
}

static void t_a_tail_unlike_its_parts_is_ignored_by_the_fold(ctest_t *test) {
    unsigned char payload[CALLER_KNOWN_BYTES + 8] = {0};
    caller_known known = {.conn = 1, .person = 1, .email_bytes = 5};
    ev_head head = {.len = CALLER_KNOWN_BYTES + 3, .kind = COUNTS_CALLER_KNOWN, .seq = 1, .time_us = 1};
    memcpy(payload, &known, sizeof known);
    memcpy(payload + sizeof known, "a@b.cde", 7);
    memset(&direct_state, 0, sizeof direct_state);
    counts_members_module.selectors[0].folds[0].fold(&direct_state, &head, payload);
    CHECK_EQ_U64(test, direct_state.book.count, 0);
    CHECK_EQ_U64(test, direct_state.book.ignored, 1);
    head.len = CALLER_KNOWN_BYTES + 5;
    counts_members_module.selectors[0].folds[0].fold(&direct_state, &head, payload);
    CHECK_EQ_U64(test, direct_state.book.count, 1);
    CHECK_EQ_U64(test, direct_state.book.members[0].email_bytes, 5);
}

static void t_a_refold_gives_the_same_book(ctest_t *test) {
    static counts_members_book before;
    CHECK(test, members_bench_open());
    CHECK(test, members_bench_admit("first@example.test"));
    CHECK(test, members_bench_admit("second@example.test"));
    CHECK_EQ_I64(test, fold(7, "third@example.test"), EVTEST_OK);
    before = *members_bench_book_state();
    CHECK_EQ_I64(test, evtest_kit_refold(members_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, members_bench_book_state(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("members_fold",
            {"a_known_of_another_person_number_is_ignored", t_a_known_of_another_person_number_is_ignored},
            {"a_known_of_a_held_email_changes_nothing_or_is_ignored", t_a_known_of_a_held_email_changes_nothing_or_is_ignored},
            {"a_known_with_an_email_not_well_formed_is_ignored", t_a_known_with_an_email_not_well_formed_is_ignored},
            {"a_known_past_the_sixty_fourth_member_is_ignored", t_a_known_past_the_sixty_fourth_member_is_ignored},
            {"the_ignored_count_saturates", t_the_ignored_count_saturates},
            {"a_count_past_the_book_is_full_and_never_indexed", t_a_count_past_the_book_is_full_and_never_indexed},
            {"a_tail_unlike_its_parts_is_ignored_by_the_fold", t_a_tail_unlike_its_parts_is_ignored_by_the_fold},
            {"a_refold_gives_the_same_book", t_a_refold_gives_the_same_book})
