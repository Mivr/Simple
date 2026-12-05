#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static bool four_contracts(void) {
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-01-01", 0);
    staff_contract civil = rb_contract_of(RB_KIM, STAFF_KIND_CIVIL, "2026-12-01", 0);
    staff_contract full = rb_contract_of(RB_JO, STAFF_KIND_FULL_TIME, "2026-12-01", 480);
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-12-01", 240);
    full.reference_months = 2;
    full.period_start_day = rb_day("2026-12-01");
    full.end_day = rb_day("2027-06-30");
    full.flags = CONTRACTS_NIGHT_WORKER;
    full.position = RB_BARMAN;
    return rb_contract(&part) && rb_contract(&owner) && rb_contract(&civil) && rb_contract(&full);
}

static void t_every_contract_is_listed_with_the_positions(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    CHECK(test, rb_scene() && four_contracts() && rb_role(RB_BARMAN, STAFF_ROLE_BAR) && rb_role(RB_SECURITY, STAFF_ROLE_DOOR));
    CHECK(test, rb_publish());
    CHECK(test, rb_says(&answered, "",
                        "Contracts: 4.\n"
                        "Contract 1 | Alex Example (1) | part_time | 4:00 a day | no summarised time | 2026-12-01 to open | "
                        "register 2026-12-01 | medical 2026-12-01 | break 30 min\n"
                        "Contract 2 | Sam Sample (2) | owner | no daily hours | no summarised time | 2026-01-01 to open | "
                        "register not yet | medical none\n"
                        "Contract 3 | Kim Sample (3) | civil | no daily hours | no summarised time | 2026-12-01 to open | "
                        "register not yet | medical none\n"
                        "Contract 4 | Jo Placeholder (4) | full_time | 8:00 a day | summarised 2 months from 2026-12 | "
                        "2026-12-01 to 2027-06-30 | register 2026-12-01 | medical 2026-12-01 | night worker | "
                        "position barman | break 30 min\n"
                        "Positions: bar barman; door security; others not counted.\n"));
}

static void t_no_contract_lists_none_and_the_positions_line(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&answered, "", "Contracts: 0.\nPositions: bar none; door none; others not counted.\n"));
}

static void t_two_positions_of_one_role_are_joined_by_a_comma(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    CHECK(test, rb_scene() && rb_role(RB_BARMAN, STAFF_ROLE_BAR) && rb_role(RB_HOST, STAFF_ROLE_BAR) && rb_publish());
    CHECK(test, rb_says(&answered, "", "Contracts: 0.\nPositions: bar barman, host; door none; others not counted.\n"));
}

static void t_a_role_of_an_unset_position_is_not_listed(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    CHECK(test, rb_scene() && rb_role(20, STAFF_ROLE_DOOR) && rb_publish());
    CHECK(test, rb_says(&answered, "", "Contracts: 0.\nPositions: bar none; door none; others not counted.\n"));
}

static void t_a_person_nobody_knows_is_shown_by_number(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    staff_contract stranger = rb_contract_of(9, STAFF_KIND_OWNER, "2026-01-01", 0);
    CHECK(test, rb_scene() && rb_contract(&stranger) && rb_publish());
    CHECK(test, rb_starts_with(&answered, "Contracts: 1.\nContract 1 | person 9 (9) | owner | "));
}

static void t_a_full_book_lists_sixty_four_contracts(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-01-01", 0);
    CHECK(test, rb_scene());
    for (unsigned count = 0; count < CONTRACTS_CAP; count++) CHECK(test, rb_contract(&owner));
    CHECK(test, rb_publish() && rb_starts_with(&answered, "Contracts: 64.\n"));
    CHECK(test, rb_contains(&answered, "Contract 64 | Sam Sample (2) | owner"));
}

static void t_a_count_past_the_array_lists_what_the_array_holds(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    CHECK(test, rb_scene());
    rb_book()->n_contracts = 4000000000u;
    CHECK(test, rb_publish() && rb_starts_with(&answered, "Contracts: 64.\n"));
}

CTEST_SUITE("view_records_list",
            {"every_contract_is_listed_with_the_positions", t_every_contract_is_listed_with_the_positions},
            {"no_contract_lists_none_and_the_positions_line", t_no_contract_lists_none_and_the_positions_line},
            {"two_positions_of_one_role_are_joined_by_a_comma", t_two_positions_of_one_role_are_joined_by_a_comma},
            {"a_role_of_an_unset_position_is_not_listed", t_a_role_of_an_unset_position_is_not_listed},
            {"a_person_nobody_knows_is_shown_by_number", t_a_person_nobody_knows_is_shown_by_number},
            {"a_full_book_lists_sixty_four_contracts", t_a_full_book_lists_sixty_four_contracts},
            {"a_count_past_the_array_lists_what_the_array_holds", t_a_count_past_the_array_lists_what_the_array_holds})
