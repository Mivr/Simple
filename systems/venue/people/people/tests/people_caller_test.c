#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static const char reader_name[] = "Invoice reader";

static void start(void) {
    (void)people_bench_open();
    (void)people_bench_person("Mira Example", "Mira@Example.com");
    (void)people_bench_person("Ana Example", "ana@example.com");
}

static void make_email(char *email, size_t length) {
    memset(email, 'e', length);
    memcpy(email + length - 12, "@example.com", 12);
    email[length] = 0;
}

static void t_caller_ask_for_a_known_email_answers_the_holder(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_ask("ana@example.com", "ana", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_known(0, people_bench_conn(), 2, "ana@example.com"));
}

static void t_caller_ask_answers_with_the_held_spelling(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_ask("MIRA@EXAMPLE.COM", "MIRA", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_known(0, people_bench_conn(), 1, "Mira@Example.com"));
}

static void t_caller_ask_compares_like_people_by_email(ctest_t *test) {
    (void)people_bench_open();
    CHECK_EQ_U64(test, people_bench_person("Bracket Example", "a[b@example.com"), 1);
    CHECK_EQ_I64(test, people_bench_ask("A[B@EXAMPLE.COM", "a", false), EVTEST_OK);
    CHECK(test, people_bench_known(0, people_bench_conn(), 1, "a[b@example.com"));
    CHECK_EQ_I64(test, people_bench_ask("a{b@example.com", "a", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_ADDED);
}

static void t_caller_named_as_the_ask_says(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "Visitor One", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_added(0, 3, "Visitor One", "visitor@example.com"));
    CHECK(test, people_bench_known(1, people_bench_conn(), 3, "visitor@example.com"));
}

static void t_the_local_part_is_stored_as_the_name(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "visitor", false), EVTEST_OK);
    CHECK(test, people_bench_added(0, 3, "visitor", "visitor@example.com"));
    CHECK_EQ_I64(test, people_bench_ask("another@example.com", "", false), EVTEST_OK);
    CHECK(test, people_bench_added(0, 3, "another", "another@example.com"));
}

static void t_full_list_refuses_the_caller(ctest_t *test) {
    (void)people_bench_open();
    people_bench_fill(PEOPLE_CAP);
    people_bench_drop(4);
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "visitor", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_refused(0, "visitor@example.com", CALLER_FULL));
}

static void t_a_refused_caller_stores_no_rejected_fact(ctest_t *test) {
    uint32_t before;
    start();
    before = people_bench_people()->n_rejected;
    CHECK_EQ_I64(test, people_bench_ask("not-an-email", "x", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_refused(0, "not-an-email", CALLER_BAD_EMAIL));
    people_bench_fill(PEOPLE_CAP - 2u);
    before = people_bench_people()->n_rejected;
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "x", true), EVTEST_OK);
    CHECK(test, people_bench_refused(0, "visitor@example.com", CALLER_FULL));
    CHECK_EQ_U64(test, people_bench_people()->n_rejected, before);
}

static void t_a_reader_with_a_long_email_is_refused_as_today(ctest_t *test) {
    char email[80];
    start();
    make_email(email, 55);
    CHECK_EQ_I64(test, people_bench_ask(email, reader_name, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_refused(0, email, CALLER_BAD_EMAIL));
    make_email(email, 54);
    CHECK_EQ_I64(test, people_bench_ask(email, reader_name, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_added(0, 3, reader_name, email));
}

static void t_a_refused_add_of_a_caller_stores_its_rejection(ctest_t *test) {
    bench_rejection rejection = {.request = PEOPLE_REQUEST_CALLER, .reason = PEOPLE_REJECT_BAD_NAME};
    uint32_t before;
    start();
    before = people_bench_people()->n_rejected;
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "Bad\x01Name", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_rejected(0, &rejection));
    CHECK(test, people_bench_refused(1, "visitor@example.com", CALLER_NOT_ADDED));
    CHECK_EQ_U64(test, people_bench_people()->n_rejected, before + 1u);
    CHECK_EQ_U64(test, people_bench_people()->n_people, 2);
}

static void t_a_caller_email_past_64_bytes_is_refused_as_given(ctest_t *test) {
    char email[CALLER_EMAIL_MAX + 1];
    start();
    make_email(email, CALLER_EMAIL_MAX);
    CHECK_EQ_I64(test, people_bench_ask(email, "x", false), EVTEST_OK);
    CHECK(test, people_bench_refused(0, email, CALLER_BAD_EMAIL));
    CHECK_EQ_I64(test, people_bench_ask("a@b", "x", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_ADDED);
    CHECK_EQ_I64(test, people_bench_ask("a@", "x", false), EVTEST_OK);
    CHECK(test, people_bench_refused(0, "a@", CALLER_BAD_EMAIL));
}

static void t_a_new_caller_is_added_known_and_announced(ctest_t *test) {
    start();
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "visitor", true), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK(test, people_bench_added(0, 3, "visitor", "visitor@example.com"));
    CHECK(test, people_bench_known(1, people_bench_conn(), 3, "visitor@example.com"));
    CHECK(test, people_bench_known(2, 0, 3, "visitor@example.com"));
    CHECK_EQ_U64(test, people_bench_people()->n_people, 3);
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "visitor", false), EVTEST_OK);
    CHECK(test, people_bench_known(0, people_bench_conn(), 3, "visitor@example.com"));
}

CTEST_SUITE("people_caller",
            {"caller_ask_for_a_known_email_answers_the_holder", t_caller_ask_for_a_known_email_answers_the_holder},
            {"caller_ask_answers_with_the_held_spelling", t_caller_ask_answers_with_the_held_spelling},
            {"caller_ask_compares_like_people_by_email", t_caller_ask_compares_like_people_by_email},
            {"caller_named_as_the_ask_says", t_caller_named_as_the_ask_says},
            {"the_local_part_is_stored_as_the_name", t_the_local_part_is_stored_as_the_name},
            {"full_list_refuses_the_caller", t_full_list_refuses_the_caller},
            {"a_refused_caller_stores_no_rejected_fact", t_a_refused_caller_stores_no_rejected_fact},
            {"a_reader_with_a_long_email_is_refused_as_today", t_a_reader_with_a_long_email_is_refused_as_today},
            {"a_refused_add_of_a_caller_stores_its_rejection", t_a_refused_add_of_a_caller_stores_its_rejection},
            {"a_caller_email_past_64_bytes_is_refused_as_given", t_a_caller_email_past_64_bytes_is_refused_as_given},
            {"a_new_caller_is_added_known_and_announced", t_a_new_caller_is_added_known_and_announced})
