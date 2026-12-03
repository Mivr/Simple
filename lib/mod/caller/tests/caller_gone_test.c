#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"

enum { ADA = 11, BEN = 22, CAL = 33, STRANGER = 99 };

static const char ada_email[] = "ada@club.example";
static const char ben_email[] = "ben@club.example";
static const char cal_email[] = "cal@club.example";

static bool fill_three(void) {
    if (!caller_bench_open()) return false;
    if (caller_bench_known(ADA, ada_email) != EVTEST_OK) return false;
    if (caller_bench_known(BEN, ben_email) != EVTEST_OK) return false;
    return caller_bench_known(CAL, cal_email) == EVTEST_OK;
}

static void t_a_person_gone_is_removed_and_the_email_finds_nobody(ctest_t *test) {
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_gone(BEN), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text(ben_email), CALLER_BENCH_NOBODY);
    CHECK(test, caller_bench_holds(ADA, ada_email) && caller_bench_holds(CAL, cal_email));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 2);
}

static void t_gone_keeps_the_order_of_the_others_and_zeroes_the_vacated_place(ctest_t *test) {
    static const caller_entry empty;
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_gone(ADA), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].person, BEN);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[1].person, CAL);
    CHECK(test, memcmp(&caller_bench_emails()->entries[2], &empty, sizeof empty) == 0);
}

static void t_gone_for_a_person_not_in_the_directory_changes_nothing(ctest_t *test) {
    static caller_emails before;
    CHECK(test, fill_three());
    before = *caller_bench_emails();
    CHECK_EQ_I64(test, caller_bench_gone(STRANGER), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_gone(0), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_gone(UINT32_MAX), EVTEST_OK);
    CHECK(test, memcmp(&before, caller_bench_emails(), sizeof before) == 0);
}

static void t_gone_on_an_empty_directory_changes_nothing(ctest_t *test) {
    static const caller_emails zero;
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_gone(ADA), EVTEST_OK);
    CHECK(test, memcmp(&zero, caller_bench_emails(), sizeof zero) == 0);
}

static void t_the_same_gone_twice_changes_nothing_the_second_time(ctest_t *test) {
    static caller_emails once;
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_gone(BEN), EVTEST_OK);
    once = *caller_bench_emails();
    CHECK_EQ_I64(test, caller_bench_gone(BEN), EVTEST_OK);
    CHECK(test, memcmp(&once, caller_bench_emails(), sizeof once) == 0);
}

static void t_a_person_gone_and_announced_again_is_found(ctest_t *test) {
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_gone(ADA), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(ADA, ada_email));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 3);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[2].person, ADA);
}

static void t_the_email_of_a_person_gone_goes_to_the_next_person(ctest_t *test) {
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_gone(ADA), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(STRANGER, ada_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(STRANGER, ada_email));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 3);
}

static void t_gone_does_not_touch_the_counters(ctest_t *test) {
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_gone(ADA), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_gone(STRANGER), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 0);
}

static void t_a_restart_empties_the_directory(ctest_t *test) {
    static const caller_emails zero;
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_known(0, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_start(2), EVTEST_OK);
    CHECK(test, memcmp(&zero, caller_bench_emails(), sizeof zero) == 0);
    CHECK_EQ_U64(test, caller_bench_find_text(ada_email), CALLER_BENCH_NOBODY);
}

static void t_the_directory_is_filled_again_after_a_restart(ctest_t *test) {
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_start(2), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(CAL, cal_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(CAL, cal_email));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
    CHECK_EQ_U64(test, caller_bench_find_text(ada_email), CALLER_BENCH_NOBODY);
}

static void t_a_restart_empties_a_full_directory_and_its_counters(ctest_t *test) {
    static const caller_emails zero;
    char email[32];
    CHECK(test, caller_bench_open());
    for (uint32_t person = 1; person <= CALLER_EMAILS_CAP + 3u; person++) {
        (void)snprintf(email, sizeof email, "p%u@club.example", (unsigned)person);
        CHECK_EQ_I64(test, caller_bench_known(person, email), EVTEST_OK);
    }
    CHECK_EQ_U64(test, caller_bench_emails()->full, 3);
    CHECK_EQ_I64(test, caller_bench_start(7), EVTEST_OK);
    CHECK(test, memcmp(&zero, caller_bench_emails(), sizeof zero) == 0);
}

static void t_the_state_after_a_restart_is_the_same_after_a_refold(ctest_t *test) {
    static caller_emails before;
    CHECK(test, fill_three());
    CHECK_EQ_I64(test, caller_bench_start(2), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ben_email), EVTEST_OK);
    before = *caller_bench_emails();
    CHECK_EQ_I64(test, evtest_kit_refold(caller_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&before, caller_bench_emails(), sizeof before) == 0);
}

CTEST_SUITE("caller_gone",
            {"a_person_gone_is_removed_and_the_email_finds_nobody",
             t_a_person_gone_is_removed_and_the_email_finds_nobody},
            {"gone_keeps_the_order_of_the_others_and_zeroes_the_place",
             t_gone_keeps_the_order_of_the_others_and_zeroes_the_vacated_place},
            {"gone_for_a_person_not_in_the_directory_changes_nothing",
             t_gone_for_a_person_not_in_the_directory_changes_nothing},
            {"gone_on_an_empty_directory_changes_nothing", t_gone_on_an_empty_directory_changes_nothing},
            {"the_same_gone_twice_changes_nothing_the_second_time",
             t_the_same_gone_twice_changes_nothing_the_second_time},
            {"a_person_gone_and_announced_again_is_found", t_a_person_gone_and_announced_again_is_found},
            {"the_email_of_a_person_gone_goes_to_the_next_person",
             t_the_email_of_a_person_gone_goes_to_the_next_person},
            {"gone_does_not_touch_the_counters", t_gone_does_not_touch_the_counters},
            {"a_restart_empties_the_directory", t_a_restart_empties_the_directory},
            {"the_directory_is_filled_again_after_a_restart", t_the_directory_is_filled_again_after_a_restart},
            {"a_restart_empties_a_full_directory_and_its_counters",
             t_a_restart_empties_a_full_directory_and_its_counters},
            {"the_state_after_a_restart_is_the_same_after_a_refold",
             t_the_state_after_a_restart_is_the_same_after_a_refold})
