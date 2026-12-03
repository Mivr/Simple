#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"

enum { CAP = CALLER_EMAILS_CAP, NEWCOMER = 5000, EXTRA = 5001 };

static const char newcomer_email[] = "newcomer@club.example";

static void email_of(uint32_t person, char *email, size_t bytes) {
    (void)snprintf(email, bytes, "p%u@club.example", (unsigned)person);
}

static bool fill(uint32_t count) {
    char email[32];
    if (!caller_bench_open()) return false;
    for (uint32_t person = 1; person <= count; person++) {
        email_of(person, email, sizeof email);
        if (caller_bench_known(person, email) != EVTEST_OK) return false;
    }
    return true;
}

static bool everyone_is_found(uint32_t first, uint32_t last) {
    char email[32];
    for (uint32_t person = first; person <= last; person++) {
        email_of(person, email, sizeof email);
        if (caller_bench_find_text(email) != person) return false;
    }
    return true;
}

static void t_the_directory_holds_256_people(ctest_t *test) {
    CHECK(test, fill(CAP));
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 0);
    CHECK(test, everyone_is_found(1, CAP));
}

static void t_the_257th_person_is_refused_and_counted(ctest_t *test) {
    CHECK(test, fill(CAP));
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, newcomer_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 1);
    CHECK_EQ_U64(test, caller_bench_find_text(newcomer_email), CALLER_BENCH_NOBODY);
}

static void t_a_refused_known_changes_only_the_full_counter(ctest_t *test) {
    static caller_emails before;
    CHECK(test, fill(CAP));
    before = *caller_bench_emails();
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, newcomer_email), EVTEST_OK);
    before.full = 1;
    CHECK(test, memcmp(&before, caller_bench_emails(), sizeof before) == 0);
}

static void t_a_full_directory_evicts_nobody_to_admit(ctest_t *test) {
    CHECK(test, fill(CAP));
    for (uint32_t extra = 0; extra < 10; extra++) {
        CHECK_EQ_I64(test, caller_bench_known(NEWCOMER + extra, newcomer_email), EVTEST_OK);
    }
    CHECK_EQ_U64(test, caller_bench_emails()->full, 10);
    CHECK(test, everyone_is_found(1, CAP));
    CHECK_EQ_U64(test, caller_bench_find_text(newcomer_email), CALLER_BENCH_NOBODY);
}

static void t_a_known_for_a_held_person_replaces_in_place_at_capacity(ctest_t *test) {
    CHECK(test, fill(CAP));
    CHECK_EQ_I64(test, caller_bench_known(7, newcomer_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 0);
    CHECK_EQ_U64(test, caller_bench_find_text(newcomer_email), 7);
    CHECK_EQ_U64(test, caller_bench_find_text("p7@club.example"), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[6].person, 7);
}

static void t_a_known_for_a_held_email_moves_it_at_capacity(ctest_t *test) {
    CHECK(test, fill(CAP));
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, "P7@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 0);
    CHECK_EQ_U64(test, caller_bench_find_text("p7@club.example"), NEWCOMER);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[6].person, NEWCOMER);
}

static void t_moving_an_email_between_held_people_frees_a_place(ctest_t *test) {
    CHECK(test, fill(CAP));
    CHECK_EQ_I64(test, caller_bench_known(5, "p9@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP - 1u);
    CHECK_EQ_U64(test, caller_bench_find_text("p9@club.example"), 5);
    CHECK_EQ_U64(test, caller_bench_find_text("p5@club.example"), CALLER_BENCH_NOBODY);
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, newcomer_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 0);
}

static void t_a_place_freed_by_gone_is_taken_by_the_next_new_person(ctest_t *test) {
    CHECK(test, fill(CAP));
    CHECK_EQ_I64(test, caller_bench_gone(100), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP - 1u);
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, newcomer_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(EXTRA, "extra@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text(newcomer_email), NEWCOMER);
    CHECK_EQ_U64(test, caller_bench_find_text("extra@club.example"), CALLER_BENCH_NOBODY);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 1);
}

static void t_one_below_the_capacity_takes_one_more_and_then_refuses(ctest_t *test) {
    CHECK(test, fill(CAP - 1u));
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, newcomer_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CAP);
    CHECK_EQ_I64(test, caller_bench_known(EXTRA, "extra@club.example"), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 1);
    CHECK(test, caller_bench_guards_hold());
}

static void t_the_counters_stop_at_the_top_of_their_type(ctest_t *test) {
    static caller_emails preset;
    CHECK(test, fill(CAP));
    preset = *caller_bench_emails();
    preset.full = UINT32_MAX;
    preset.ignored = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(caller_bench_kit(), "caller.emails", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, newcomer_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(NEWCOMER, ""), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->full, UINT32_MAX);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, UINT32_MAX);
}

CTEST_SUITE("caller_full",
            {"the_directory_holds_256_people", t_the_directory_holds_256_people},
            {"the_257th_person_is_refused_and_counted", t_the_257th_person_is_refused_and_counted},
            {"a_refused_known_changes_only_the_full_counter", t_a_refused_known_changes_only_the_full_counter},
            {"a_full_directory_evicts_nobody_to_admit", t_a_full_directory_evicts_nobody_to_admit},
            {"a_known_for_a_held_person_replaces_in_place_at_capacity",
             t_a_known_for_a_held_person_replaces_in_place_at_capacity},
            {"a_known_for_a_held_email_moves_it_at_capacity", t_a_known_for_a_held_email_moves_it_at_capacity},
            {"moving_an_email_between_held_people_frees_a_place",
             t_moving_an_email_between_held_people_frees_a_place},
            {"a_place_freed_by_gone_is_taken_by_the_next_new_person",
             t_a_place_freed_by_gone_is_taken_by_the_next_new_person},
            {"one_below_the_capacity_takes_one_more_and_then_refuses",
             t_one_below_the_capacity_takes_one_more_and_then_refuses},
            {"the_counters_stop_at_the_top_of_their_type", t_the_counters_stop_at_the_top_of_their_type})
