#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static const char kAlexLine[] =
    "Contract 1 | Alex Example (1) | part_time | 4:00 a day | no summarised time | 2026-12-01 to open | "
    "register 2026-12-01 | medical 2026-12-01 | break 30 min\n";

static bool one_contract(void) {
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-12-01", 240);
    return rb_scene() && rb_contract(&part) && rb_publish();
}

static staff_answered_records put_answer(uint8_t outcome, uint16_t contract, uint32_t person) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_SET_CONTRACT, outcome);
    answered.contract = contract;
    answered.person = person;
    return answered;
}

static void t_a_new_contract_is_added_for_its_person(ctest_t *test) {
    staff_answered_records answered = put_answer(STAFF_OUTCOME_CHANGED, 2, RB_KIM);
    staff_contract civil = rb_contract_of(RB_KIM, STAFF_KIND_CIVIL, "2026-12-02", 0);
    answered.shifts = 1;
    CHECK(test, one_contract() && rb_contract(&civil) && rb_publish());
    CHECK(test, rb_says(&answered, "",
                        "Added contract 2 for Kim Sample (3).\n"
                        "Contract 2 | Kim Sample (3) | civil | no daily hours | no summarised time | 2026-12-02 to open | "
                        "register not yet | medical none\n"));
}

static void t_a_held_contract_is_changed(ctest_t *test) {
    staff_answered_records answered = put_answer(STAFF_OUTCOME_CHANGED, 1, RB_ALEX);
    CHECK(test, one_contract());
    CHECK(test, rb_says(&answered, "", "Changed contract 1.\nContract 1 | Alex Example (1) | part_time | 4:00 a day | "
                                       "no summarised time | 2026-12-01 to open | register 2026-12-01 | medical 2026-12-01 | "
                                       "break 30 min\n"));
}

static void t_the_same_contract_again_is_unchanged(ctest_t *test) {
    staff_answered_records answered = put_answer(STAFF_OUTCOME_UNCHANGED, 1, RB_ALEX);
    char expected[sizeof "Unchanged.\n" + sizeof kAlexLine];
    CHECK(test, one_contract());
    (void)snprintf(expected, sizeof expected, "Unchanged.\n%s", kAlexLine);
    CHECK(test, rb_says(&answered, "", expected));
}

static void t_a_contract_that_the_book_does_not_hold_is_not_recorded(ctest_t *test) {
    staff_answered_records added = put_answer(STAFF_OUTCOME_CHANGED, 9, RB_ALEX);
    staff_answered_records same = put_answer(STAFF_OUTCOME_UNCHANGED, 0, RB_ALEX);
    CHECK(test, one_contract());
    CHECK(test, rb_says_error(&added, "", "Not changed: the change could not be recorded.\n"));
    CHECK(test, rb_says_error(&same, "", "Not changed: the change could not be recorded.\n"));
}

static void t_a_summarised_full_time_contract_shows_its_terms(ctest_t *test) {
    staff_answered_records answered = put_answer(STAFF_OUTCOME_CHANGED, 1, RB_JO);
    staff_contract full = rb_contract_of(RB_JO, STAFF_KIND_FULL_TIME, "2026-12-01", 480);
    full.reference_months = 1;
    full.period_start_day = rb_day("2026-12-01");
    full.flags = CONTRACTS_NIGHT_WORKER;
    full.position = 30;
    full.break_minutes = 0;
    CHECK(test, rb_scene() && rb_contract(&full) && rb_publish());
    CHECK(test, rb_contains(&answered, "8:00 a day | summarised 1 month from 2026-12 | 2026-12-01 to open | "));
    CHECK(test, rb_contains(&answered, " | night worker | position position 30\n"));
}

static void t_overlapping_records_are_refused_with_the_first_shared_day(ctest_t *test) {
    staff_answered_records answered = put_answer(STAFF_OUTCOME_REFUSED, 2, RB_ALEX);
    answered.reason = STAFF_CONTRACT_REASON_OVERLAP;
    answered.shifts = 1;
    answered.month_day = rb_day("2026-12-15");
    CHECK(test, one_contract());
    CHECK(test, rb_says(&answered, "", "Refused: Alex Example (1) already has contract 1 on 2026-12-15; end it first. Nothing changed.\n"));
}

static void t_an_overlap_that_names_nothing_is_the_general_refusal(ctest_t *test) {
    staff_answered_records answered = put_answer(STAFF_OUTCOME_REFUSED, 2, RB_ALEX);
    answered.reason = STAFF_CONTRACT_REASON_OVERLAP;
    CHECK(test, one_contract());
    CHECK(test, rb_says(&answered, "", "Refused: the change is not valid (reason 4); nothing changed.\n"));
}

static void t_rejections_print_their_words(ctest_t *test) {
    static const struct {
        uint8_t reason;
        const char *text;
    } rows[] = {
        {STAFF_CONTRACT_REASON_BAD_FIELD, "Refused: the contract is not valid (a field outside its limits); nothing changed.\n"},
        {STAFF_CONTRACT_REASON_BAD_DATE, "Refused: the dates are not valid (end_date before start_date, or a day outside its range); "
                                         "nothing changed.\n"},
        {STAFF_CONTRACT_REASON_UNKNOWN, "Refused: the person, contract or position is not known; nothing changed.\n"},
        {STAFF_CONTRACT_REASON_FIXED, "Refused: the person of a contract cannot change; add a new contract. Nothing changed.\n"},
        {STAFF_CONTRACT_REASON_FULL, "Refused: the list of contracts is full (64); nothing changed.\n"},
        {STAFF_CONTRACT_REASON_STAGING, "Refused: the shifts changed while approving; nothing changed.\n"},
        {0, "Refused: the change is not valid (reason 0); nothing changed.\n"}};
    CHECK(test, one_contract());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        staff_answered_records answered = put_answer(STAFF_OUTCOME_REFUSED, 1, RB_ALEX);
        answered.reason = rows[index].reason;
        CHECK(test, rb_says(&answered, "", rows[index].text));
    }
}

CTEST_SUITE("view_records_contract",
            {"a_new_contract_is_added_for_its_person", t_a_new_contract_is_added_for_its_person},
            {"a_held_contract_is_changed", t_a_held_contract_is_changed},
            {"the_same_contract_again_is_unchanged", t_the_same_contract_again_is_unchanged},
            {"a_contract_that_the_book_does_not_hold_is_not_recorded", t_a_contract_that_the_book_does_not_hold_is_not_recorded},
            {"a_summarised_full_time_contract_shows_its_terms", t_a_summarised_full_time_contract_shows_its_terms},
            {"overlapping_records_are_refused_with_the_first_shared_day", t_overlapping_records_are_refused_with_the_first_shared_day},
            {"an_overlap_that_names_nothing_is_the_general_refusal", t_an_overlap_that_names_nothing_is_the_general_refusal},
            {"rejections_print_their_words", t_rejections_print_their_words})
