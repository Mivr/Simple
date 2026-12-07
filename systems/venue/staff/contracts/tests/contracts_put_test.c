#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

static uint8_t put_outcome(const staff_contract *contract) {
    return bench_put_verdict(contract);
}

static uint8_t role_outcome(uint8_t position, uint8_t role) {
    return bench_role_verdict(position, role);
}

static staff_contract part_time(void) {
    return bench_contract(BENCH_BEN, STAFF_KIND_PART_TIME, "2026-10-15", BENCH_PART_DAILY);
}

static void t_a_new_contract_gets_the_next_id(ctest_t *test) {
    staff_contract contract = part_time();
    staff_contract owner = bench_contract(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    CHECK(test, bench_scene());
    CHECK(test, contracts_bench_put(&owner));
    CHECK(test, contracts_bench_put(&contract));
    CHECK_EQ_U64(test, contracts_bench_book()->n_contracts, 2);
    CHECK_EQ_U64(test, contracts_get(contracts_bench_book(), 2)->contract, 2);
    CHECK_EQ_U64(test, contracts_get(contracts_bench_book(), 2)->person, BENCH_BEN);
    CHECK_EQ_U64(test, contracts_get(contracts_bench_book(), 1)->kind, STAFF_KIND_OWNER);
}

static void t_a_contract_with_a_field_outside_its_limits_is_bad_field(ctest_t *test) {
    staff_contract base = part_time(), contract;
    CHECK(test, bench_scene());
    contract = base, contract.kind = 0;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.daily_minutes = CONTRACTS_PART_TIME_MINUTES_MIN - 1;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.daily_minutes = CONTRACTS_FULL_TIME_MINUTES;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.kind = STAFF_KIND_FULL_TIME, contract.daily_minutes = CONTRACTS_PART_TIME_MINUTES_MAX;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.kind = STAFF_KIND_OWNER;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.reference_months = STAFF_REFERENCE_MONTHS_MAX + 1;
    contract.period_start_day = contracts_bench_month("2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.break_minutes = STAFF_BREAK_MAX + 1;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.flags = 2;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = base, contract.reserved[6] = 1;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, contracts_bench_book()->n_contracts, 0);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 9);
}

static void t_a_period_start_is_a_first_day_and_needs_summarised_time(ctest_t *test) {
    staff_contract contract = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    CHECK(test, bench_scene());
    contract.period_start_day += 1;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = part_time();
    contract.period_start_day = contracts_bench_month("2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = bench_contract(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    contract.reference_months = 1;
    contract.period_start_day = contracts_bench_month("2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_FIELD);
    contract = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), BENCH_ACCEPTED);
}

static void t_days_out_of_range_or_reversed_are_bad_date(ctest_t *test) {
    staff_contract base = part_time(), contract;
    CHECK(test, bench_scene());
    contract = base, contract.start_day = 0;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_DATE);
    contract = base, contract.end_day = contract.start_day - 1;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_DATE);
    contract = base, contract.register_day = STAFF_DAY_MAX + 1;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_DATE);
    contract = base, contract.medical_day = 5;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_BAD_DATE);
    contract = base, contract.end_day = contract.start_day;
    CHECK_EQ_U64(test, put_outcome(&contract), BENCH_ACCEPTED);
}

static void t_an_unknown_person_contract_or_position_is_unknown(ctest_t *test) {
    staff_contract base = part_time(), contract;
    CHECK(test, bench_scene());
    contract = base, contract.person = 99;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_UNKNOWN);
    contract = base, contract.contract = 7;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_UNKNOWN);
    contract = base, contract.position = 9;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_UNKNOWN);
    contract = base, contract.position = BENCH_BAR;
    CHECK_EQ_U64(test, put_outcome(&contract), BENCH_ACCEPTED);
}

static void t_a_refusal_carries_the_id_command_reason_and_person(ctest_t *test) {
    staff_contract contract = part_time();
    staff_contract_refusal rejected;
    CHECK(test, bench_scene());
    contract.contract = 7;
    CHECK_EQ_I64(test, bench_send_put(&contract), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_count(), 2);
    rejected = contracts_bench_refusal(0);
    CHECK_EQ_U64(test, rejected.subject, 7);
    CHECK_EQ_U64(test, rejected.command, STAFF_CONTRACT_COMMAND_PUT);
    CHECK_EQ_U64(test, rejected.reason, STAFF_CONTRACT_REASON_UNKNOWN);
    CHECK_EQ_U64(test, rejected.person, BENCH_BEN);
    CHECK_EQ_U64(test, rejected.reserved_tail, 0);
    CHECK_EQ_U64(test, contracts_bench_answered(1).outcome, STAFF_OUTCOME_REFUSED);
}

static void t_the_person_of_a_contract_cannot_change(ctest_t *test) {
    staff_contract contract = part_time();
    CHECK(test, bench_scene());
    CHECK(test, contracts_bench_put(&contract));
    contract.contract = 1;
    contract.person = BENCH_CAI;
    CHECK_EQ_U64(test, put_outcome(&contract), STAFF_CONTRACT_REASON_FIXED);
}

static void t_an_equal_contract_changes_nothing_and_a_change_keeps_the_id(ctest_t *test) {
    staff_contract contract = part_time();
    CHECK(test, bench_scene());
    CHECK(test, contracts_bench_put(&contract));
    contract.contract = 1;
    CHECK_EQ_U64(test, put_outcome(&contract), BENCH_NOTHING);
    contract.end_day = contracts_bench_day("2027-03-31");
    CHECK_EQ_U64(test, put_outcome(&contract), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_contracts, 1);
    CHECK_EQ_I64(test, contracts_get(contracts_bench_book(), 1)->end_day, contracts_bench_day("2027-03-31"));
}

static void t_two_employment_records_of_one_person_cannot_share_a_day(ctest_t *test) {
    staff_contract first = part_time();
    staff_contract second = bench_contract(BENCH_BEN, STAFF_KIND_FULL_TIME, "2026-12-31", 480);
    CHECK(test, bench_scene());
    first.end_day = contracts_bench_day("2026-12-31");
    CHECK(test, contracts_bench_put(&first));
    CHECK_EQ_U64(test, put_outcome(&second), STAFF_CONTRACT_REASON_OVERLAP);
    second.start_day = contracts_bench_day("2027-01-01");
    CHECK_EQ_U64(test, put_outcome(&second), BENCH_ACCEPTED);
    second = bench_contract(BENCH_BEN, STAFF_KIND_OWNER, "2026-01-01", 0);
    CHECK_EQ_U64(test, put_outcome(&second), STAFF_CONTRACT_REASON_OVERLAP);
    second = bench_contract(BENCH_BEN, STAFF_KIND_CIVIL, "2026-11-01", 0);
    CHECK_EQ_U64(test, put_outcome(&second), BENCH_ACCEPTED);
}

static void t_an_overlap_names_the_other_contract_and_the_first_shared_day(ctest_t *test) {
    staff_contract owner = bench_contract(BENCH_BEN, STAFF_KIND_OWNER, "2026-11-01", 0);
    staff_contract later = bench_contract(BENCH_BEN, STAFF_KIND_FULL_TIME, "2026-12-15", 480);
    staff_answered_records answered;
    CHECK(test, bench_scene());
    CHECK(test, contracts_bench_put(&owner));
    CHECK_EQ_U64(test, put_outcome(&later), STAFF_CONTRACT_REASON_OVERLAP);
    answered = contracts_bench_answered(contracts_bench_count() - 1u);
    CHECK_EQ_U64(test, answered.shifts, 1);
    CHECK_EQ_I64(test, answered.month_day, contracts_bench_day("2026-12-15"));
    CHECK_EQ_U64(test, answered.person, BENCH_BEN);
    later.start_day = contracts_bench_day("2026-10-01");
    CHECK_EQ_U64(test, put_outcome(&later), STAFF_CONTRACT_REASON_OVERLAP);
    CHECK_EQ_I64(test, contracts_bench_answered(contracts_bench_count() - 1u).month_day, contracts_bench_day("2026-11-01"));
}

static void t_a_contract_ending_the_day_another_starts_overlaps(ctest_t *test) {
    staff_contract later = bench_contract(BENCH_BEN, STAFF_KIND_FULL_TIME, "2026-12-01", 480);
    staff_contract earlier = bench_contract(BENCH_BEN, STAFF_KIND_PART_TIME, "2026-10-15", BENCH_PART_DAILY);
    CHECK(test, bench_scene());
    CHECK(test, contracts_bench_put(&later));
    earlier.end_day = contracts_bench_day("2026-12-01");
    CHECK_EQ_U64(test, put_outcome(&earlier), STAFF_CONTRACT_REASON_OVERLAP);
    earlier.end_day = contracts_bench_day("2026-11-30");
    CHECK_EQ_U64(test, put_outcome(&earlier), BENCH_ACCEPTED);
}

static void t_the_sixty_fifth_contract_is_full(ctest_t *test) {
    staff_contract civil = bench_contract(BENCH_EVA, STAFF_KIND_CIVIL, "2026-01-01", 0);
    int index;
    bool all = true;
    CHECK(test, bench_scene());
    for (index = 0; index < CONTRACTS_CAP; index++) {
        civil.start_day = contracts_bench_day("2026-01-01") + index;
        all = all && contracts_bench_put(&civil);
    }
    CHECK(test, all);
    civil.start_day = contracts_bench_day("2027-01-01");
    CHECK_EQ_U64(test, put_outcome(&civil), STAFF_CONTRACT_REASON_FULL);
    civil.contract = CONTRACTS_CAP;
    CHECK_EQ_U64(test, put_outcome(&civil), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_contracts, CONTRACTS_CAP);
}

static void t_a_role_is_set_once_and_checked(ctest_t *test) {
    CHECK(test, bench_scene());
    CHECK_EQ_U64(test, role_outcome(BENCH_BAR, STAFF_ROLE_NONE), BENCH_NOTHING);
    CHECK_EQ_U64(test, role_outcome(BENCH_BAR, STAFF_ROLE_BAR), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, role_outcome(BENCH_BAR, STAFF_ROLE_BAR), BENCH_NOTHING);
    CHECK_EQ_U64(test, role_outcome(BENCH_BAR, 3), STAFF_CONTRACT_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, role_outcome(9, STAFF_ROLE_DOOR), STAFF_CONTRACT_REASON_UNKNOWN);
    CHECK_EQ_U64(test, role_outcome(0, STAFF_ROLE_DOOR), STAFF_CONTRACT_REASON_UNKNOWN);
    CHECK_EQ_U64(test, role_outcome(BENCH_DOOR, STAFF_ROLE_DOOR), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_role_of(contracts_bench_book(), BENCH_BAR), STAFF_ROLE_BAR);
    CHECK_EQ_U64(test, contracts_role_of(contracts_bench_book(), BENCH_DOOR), STAFF_ROLE_DOOR);
    CHECK_EQ_U64(test, contracts_role_of(contracts_bench_book(), BENCH_DJ), STAFF_ROLE_NONE);
    CHECK_EQ_U64(test, role_outcome(BENCH_BAR, STAFF_ROLE_NONE), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_role_of(contracts_bench_book(), BENCH_BAR), STAFF_ROLE_NONE);
}

static void t_a_role_with_reserved_bytes_is_bad_field(ctest_t *test) {
    staff_put_role request = {.call = contracts_bench_call(STAFF_TOOL_SET_ROLE), .position = BENCH_BAR, .role = STAFF_ROLE_BAR};
    bench_payload payload = {&request, sizeof request, NULL, 0};
    CHECK(test, bench_scene());
    request.reserved[5] = 1;
    CHECK_EQ_I64(test, bench_send_full(STAFF_CONTRACTS_PUT_ROLE, &payload, contracts_bench_seconds(BENCH_NOW)), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_FIELD);
}

static void t_the_contract_selectors_find_the_contract_of_a_day(ctest_t *test) {
    staff_contract first = part_time(), civil = bench_contract(BENCH_BEN, STAFF_KIND_CIVIL, "2026-09-01", 0);
    const staff_contract *listed[4];
    CHECK(test, bench_scene());
    first.end_day = contracts_bench_day("2026-12-31");
    CHECK(test, contracts_bench_put(&civil));
    CHECK(test, contracts_bench_put(&first));
    CHECK_EQ_U64(test, contracts_list(contracts_bench_book(), listed, 4), 2);
    CHECK_EQ_U64(test, listed[1]->kind, STAFF_KIND_PART_TIME);
    CHECK_EQ_U64(test, contracts_of(contracts_bench_book(), BENCH_BEN, contracts_bench_day("2026-11-02"))->kind, STAFF_KIND_PART_TIME);
    CHECK_EQ_U64(test, contracts_of(contracts_bench_book(), BENCH_BEN, contracts_bench_day("2027-01-02"))->kind, STAFF_KIND_CIVIL);
    CHECK(test, contracts_of(contracts_bench_book(), BENCH_BEN, contracts_bench_day("2026-08-31")) == NULL);
    CHECK(test, contracts_declared(contracts_bench_book(), BENCH_BEN, contracts_bench_day("2026-12-31")));
    CHECK(test, !contracts_declared(contracts_bench_book(), BENCH_BEN, contracts_bench_day("2027-01-01")));
    CHECK(test, !contracts_declared(contracts_bench_book(), BENCH_CAI, contracts_bench_day("2026-11-02")));
}

CTEST_SUITE("contracts_put",
    {"a_new_contract_gets_the_next_id", t_a_new_contract_gets_the_next_id},
    {"a_contract_with_a_field_outside_its_limits_is_bad_field",
     t_a_contract_with_a_field_outside_its_limits_is_bad_field},
    {"a_period_start_is_a_first_day_and_needs_summarised_time",
     t_a_period_start_is_a_first_day_and_needs_summarised_time},
    {"days_out_of_range_or_reversed_are_bad_date", t_days_out_of_range_or_reversed_are_bad_date},
    {"an_unknown_person_contract_or_position_is_unknown", t_an_unknown_person_contract_or_position_is_unknown},
    {"a_refusal_carries_the_id_command_reason_and_person", t_a_refusal_carries_the_id_command_reason_and_person},
    {"the_person_of_a_contract_cannot_change", t_the_person_of_a_contract_cannot_change},
    {"an_equal_contract_changes_nothing_and_a_change_keeps_the_id",
     t_an_equal_contract_changes_nothing_and_a_change_keeps_the_id},
    {"two_employment_records_of_one_person_cannot_share_a_day",
     t_two_employment_records_of_one_person_cannot_share_a_day},
    {"an_overlap_names_the_other_contract_and_the_first_shared_day",
     t_an_overlap_names_the_other_contract_and_the_first_shared_day},
    {"a_contract_ending_the_day_another_starts_overlaps", t_a_contract_ending_the_day_another_starts_overlaps},
    {"the_sixty_fifth_contract_is_full", t_the_sixty_fifth_contract_is_full},
    {"a_role_is_set_once_and_checked", t_a_role_is_set_once_and_checked},
    {"a_role_with_reserved_bytes_is_bad_field", t_a_role_with_reserved_bytes_is_bad_field},
    {"the_contract_selectors_find_the_contract_of_a_day", t_the_contract_selectors_find_the_contract_of_a_day})
