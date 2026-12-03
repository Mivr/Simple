#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

static void t_a_new_email_gets_the_next_person(ctest_t *test) {
    const counts_members_book *book;
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, members_bench_ask("first@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(1, "first@example.test"));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(members_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, members_bench_ask("second@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(2, "second@example.test"));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(members_bench_kit()), EVTEST_OK);
    book = members_bench_book_state();
    CHECK(test, book != NULL);
    if (book == NULL) return;
    CHECK_EQ_U64(test, book->count, 2);
    CHECK_EQ_U64(test, book->ignored, 0);
    CHECK_EQ_U64(test, book->members[1].person, 2);
    CHECK_EQ_MEM(test, book->members[1].email, book->members[1].email_bytes, "second@example.test", 19);
}

static void t_an_ask_alone_adds_no_member(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, members_bench_ask("first@example.test"), EVTEST_OK);
    CHECK_EQ_I64(test, members_bench_ask("first@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(1, "first@example.test"));
    CHECK_EQ_U64(test, members_bench_book_state()->count, 0);
}

static void t_a_held_email_gets_its_holder(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK(test, members_bench_admit("first@example.test"));
    CHECK(test, members_bench_admit("second@example.test"));
    CHECK_EQ_I64(test, members_bench_ask("first@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(1, "first@example.test"));
    CHECK_EQ_I64(test, members_bench_ask("second@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(2, "second@example.test"));
    CHECK_EQ_U64(test, members_bench_book_state()->count, 2);
}

static void t_a_held_email_in_another_case_gets_the_held_spelling(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK(test, members_bench_admit("First@Example.test"));
    CHECK_EQ_I64(test, members_bench_ask("FIRST@example.TEST"), EVTEST_OK);
    CHECK(test, members_bench_only_known(1, "First@Example.test"));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(members_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, members_bench_book_state()->count, 1);
    CHECK_EQ_U64(test, members_bench_book_state()->ignored, 0);
}

static void t_the_65th_member_is_refused_full(ctest_t *test) {
    char email[24];
    CHECK(test, members_bench_open());
    for (uint32_t index = 1; index <= COUNTS_MEMBERS_MAX; index++) {
        (void)snprintf(email, sizeof email, "member%u@example.test", index);
        CHECK(test, members_bench_admit(email));
    }
    CHECK_EQ_U64(test, members_bench_book_state()->count, COUNTS_MEMBERS_MAX);
    CHECK_EQ_I64(test, members_bench_ask("member65@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_refused("member65@example.test", 21, CALLER_FULL));
    CHECK_EQ_I64(test, members_bench_ask("member64@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(64, "member64@example.test"));
}

static void t_the_name_part_is_not_kept(ctest_t *test) {
    const char *email = "first@example.test";
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, members_bench_ask_bytes(email, (uint32_t)strlen(email), "A Very Long Name Indeed"), EVTEST_OK);
    CHECK(test, members_bench_only_known(1, email));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(members_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, members_bench_book_state()->members[0].email_bytes, strlen(email));
    CHECK_EQ_U64(test, members_bench_book_state()->members[0].reserved, 0);
}

static void t_a_tail_unlike_its_parts_is_ignored(ctest_t *test) {
    static members_bench_book out;
    static counts_members_book book;
    const char *tail = "a@b.orgabc";
    members_bench_direct(&book, tail, 10, &out);
    CHECK_EQ_U64(test, out.reserves, 1);
    members_bench_direct(&book, tail, 9, &out);
    CHECK_EQ_U64(test, out.reserves, 0);
    members_bench_direct(&book, tail, 11, &out);
    CHECK_EQ_U64(test, out.reserves, 0);
    members_bench_direct(&book, NULL, 0, &out);
    CHECK_EQ_U64(test, out.reserves, 0);
    members_bench_direct(&book, tail, UINT32_MAX, &out);
    CHECK_EQ_U64(test, out.reserves, 0);
}

static void t_a_layout_unlike_its_parts_is_invalid_even_stored(ctest_t *test) {
    caller_ask ask = {.conn = 1, .email_bytes = 3, .name_bytes = 2};
    unsigned char bytes[CALLER_ASK_BYTES + 8] = {0};
    evtest_event event = {.kind = COUNTS_CALLER_ASK, .len = sizeof bytes, .payload = bytes, .time_us = 1, .stored = true};
    memcpy(bytes, &ask, sizeof ask);
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, evtest_kit_deliver(members_bench_kit(), &event), EVTEST_INVALID);
}

CTEST_SUITE("members_ask",
            {"a_new_email_gets_the_next_person", t_a_new_email_gets_the_next_person},
            {"an_ask_alone_adds_no_member", t_an_ask_alone_adds_no_member},
            {"a_held_email_gets_its_holder", t_a_held_email_gets_its_holder},
            {"a_held_email_in_another_case_gets_the_held_spelling", t_a_held_email_in_another_case_gets_the_held_spelling},
            {"the_65th_member_is_refused_full", t_the_65th_member_is_refused_full},
            {"the_name_part_is_not_kept", t_the_name_part_is_not_kept},
            {"a_tail_unlike_its_parts_is_ignored", t_a_tail_unlike_its_parts_is_ignored},
            {"a_layout_unlike_its_parts_is_invalid_even_stored", t_a_layout_unlike_its_parts_is_invalid_even_stored})
