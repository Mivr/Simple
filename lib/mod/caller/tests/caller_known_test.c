#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"

enum { ADA = 11, BEN = 22, CAL = 33 };

static const char ada_email[] = "ada@club.example";
static const char ben_email[] = "ben@club.example";
static const char cal_email[] = "cal@club.example";

static bool holds_exactly(const caller_emails *held, uint32_t count) {
    return held != NULL && held->count == count && held->full == 0u && held->ignored == 0u;
}

static void t_a_known_person_is_found_by_the_email(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(ADA, ada_email));
    CHECK(test, holds_exactly(caller_bench_emails(), 1));
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].person, ADA);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].email_bytes, sizeof ada_email - 1u);
    CHECK(test, caller_bench_guards_hold());
}

static void t_two_people_are_found_each_by_their_own_email(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ben_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(ADA, ada_email) && caller_bench_holds(BEN, ben_email));
    CHECK_EQ_U64(test, caller_bench_find_text(cal_email), CALLER_BENCH_NOBODY);
    CHECK(test, holds_exactly(caller_bench_emails(), 2));
}

static void t_a_person_announced_again_with_a_new_email_loses_the_old_one(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(ADA, cal_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text(ada_email), CALLER_BENCH_NOBODY);
    CHECK(test, caller_bench_holds(ADA, cal_email));
    CHECK(test, holds_exactly(caller_bench_emails(), 1));
}

static void t_an_email_announced_for_another_person_moves_to_that_person(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ada_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(BEN, ada_email));
    CHECK(test, holds_exactly(caller_bench_emails(), 1));
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].person, BEN);
}

static void t_a_move_to_a_person_who_has_an_entry_leaves_one_entry_for_each_email(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ben_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ada_email), EVTEST_OK);
    CHECK(test, caller_bench_holds(BEN, ada_email));
    CHECK_EQ_U64(test, caller_bench_find_text(ben_email), CALLER_BENCH_NOBODY);
    CHECK(test, holds_exactly(caller_bench_emails(), 1));
}

static void t_the_move_leaves_the_person_of_the_old_email_without_any_entry(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ada_email), EVTEST_OK);
    for (uint32_t index = 0; index < caller_bench_emails()->count; index++) {
        CHECK(test, caller_bench_emails()->entries[index].person != ADA);
    }
}

static void t_the_same_known_twice_changes_nothing_the_second_time(ctest_t *test) {
    static caller_emails once;
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ben_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    once = *caller_bench_emails();
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK(test, memcmp(&once, caller_bench_emails(), sizeof once) == 0);
    CHECK(test, holds_exactly(caller_bench_emails(), 2));
}

static void t_a_known_that_changes_only_the_case_stores_the_new_spelling(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(ADA, "Ada@Club.Example"), EVTEST_OK);
    CHECK(test, holds_exactly(caller_bench_emails(), 1));
    CHECK_EQ_MEM(test, caller_bench_emails()->entries[0].email, 16, "Ada@Club.Example", 16);
    CHECK(test, caller_bench_holds(ADA, ada_email));
}

static void t_a_known_answer_with_a_connection_folds_as_any_known(ctest_t *test) {
    static caller_bench_record record;
    caller_bench_known_record(&record, ADA, ada_email, sizeof ada_email - 1u);
    caller_known fixed;
    memcpy(&fixed, record.bytes, sizeof fixed);
    fixed.conn = UINT64_MAX;
    memcpy(record.bytes, &fixed, sizeof fixed);
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_fold(CALLER_BENCH_KNOWN, &record, false), EVTEST_OK);
    CHECK(test, caller_bench_holds(ADA, ada_email));
    CHECK(test, holds_exactly(caller_bench_emails(), 1));
}

static void t_a_replaced_entry_keeps_its_place_and_a_new_person_goes_last(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ben_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(ADA, cal_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].person, ADA);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[1].person, BEN);
    CHECK_EQ_I64(test, caller_bench_known(CAL, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[2].person, CAL);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 3);
}

static void t_an_email_moved_to_a_new_person_takes_the_place_of_its_holder(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ben_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(CAL, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 2);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].person, CAL);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[1].person, BEN);
}

static void t_the_directory_is_a_function_of_the_stored_facts_after_a_refold(ctest_t *test) {
    static caller_emails before;
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(BEN, cal_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_gone(CAL), EVTEST_OK);
    before = *caller_bench_emails();
    CHECK_EQ_I64(test, evtest_kit_refold(caller_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&before, caller_bench_emails(), sizeof before) == 0);
}

CTEST_SUITE("caller_known",
            {"a_known_person_is_found_by_the_email", t_a_known_person_is_found_by_the_email},
            {"two_people_are_found_each_by_their_own_email", t_two_people_are_found_each_by_their_own_email},
            {"a_person_announced_again_with_a_new_email_loses_the_old_one",
             t_a_person_announced_again_with_a_new_email_loses_the_old_one},
            {"an_email_announced_for_another_person_moves_to_that_person",
             t_an_email_announced_for_another_person_moves_to_that_person},
            {"a_move_to_a_person_who_has_an_entry_leaves_one_entry",
             t_a_move_to_a_person_who_has_an_entry_leaves_one_entry_for_each_email},
            {"the_move_leaves_the_old_person_without_any_entry",
             t_the_move_leaves_the_person_of_the_old_email_without_any_entry},
            {"the_same_known_twice_changes_nothing_the_second_time",
             t_the_same_known_twice_changes_nothing_the_second_time},
            {"a_known_that_changes_only_the_case_stores_the_new_spelling",
             t_a_known_that_changes_only_the_case_stores_the_new_spelling},
            {"a_known_answer_with_a_connection_folds_as_any_known",
             t_a_known_answer_with_a_connection_folds_as_any_known},
            {"a_replaced_entry_keeps_its_place_and_a_new_person_goes_last",
             t_a_replaced_entry_keeps_its_place_and_a_new_person_goes_last},
            {"an_email_moved_to_a_new_person_takes_its_holders_place",
             t_an_email_moved_to_a_new_person_takes_the_place_of_its_holder},
            {"the_directory_is_a_function_of_the_stored_facts",
             t_the_directory_is_a_function_of_the_stored_facts_after_a_refold})
