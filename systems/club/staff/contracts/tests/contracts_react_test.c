#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/contracts/tests/cfx.h"

static uint8_t put_outcome(const contracts_contract_t *contract) {
    return cfx_outcome(CONTRACTS_PUT, contract, sizeof *contract, CONTRACTS_CONTRACT_SET);
}

static uint8_t role_outcome(uint8_t position, uint8_t role) {
    contracts_role_t record;
    memset(&record, 0, sizeof record);
    record.position = position;
    record.role = role;
    return cfx_outcome(CONTRACTS_PUT_ROLE, &record, sizeof record, CONTRACTS_ROLE_SET);
}

static contracts_contract_t part_time(void) {
    return cfx_contract(CFX_BEN, CONTRACTS_PART_TIME, "2026-10-15", CFX_PART_DAILY);
}

static void t_a_new_contract_gets_the_next_id(ctest_t *test) {
    contracts_contract_t contract = part_time();
    contracts_contract_t owner = cfx_contract(CFX_ANA, CONTRACTS_OWNER, "2025-03-01", 0);
    CHECK(test, cfx_open());
    CHECK(test, cfx_put(&owner));
    CHECK(test, cfx_put(&contract));
    CHECK_EQ_U64(test, cfx_contracts()->n_contracts, 2);
    CHECK_EQ_U64(test, contracts_get(cfx_contracts(), 2)->contract, 2);
    CHECK_EQ_U64(test, contracts_get(cfx_contracts(), 2)->person, CFX_BEN);
    CHECK_EQ_U64(test, contracts_get(cfx_contracts(), 1)->kind, CONTRACTS_OWNER);
}

static void t_a_contract_with_a_field_outside_its_limits_is_bad_field(ctest_t *test) {
    contracts_contract_t base = part_time(), contract;
    CHECK(test, cfx_open());
    contract = base, contract.kind = 0;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.daily_minutes = CONTRACTS_PART_TIME_MINUTES_MIN - 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.daily_minutes = CONTRACTS_FULL_TIME_MINUTES;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.kind = CONTRACTS_FULL_TIME, contract.daily_minutes = CONTRACTS_PART_TIME_MINUTES_MAX;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.kind = CONTRACTS_OWNER;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.reference_months = CONTRACTS_REFERENCE_MONTHS_MAX + 1;
    contract.period_start_day = cfx_month("2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.break_minutes = CONTRACTS_BREAK_MINUTES_MAX + 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.flags = 2;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = base, contract.reserved[38] = 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, cfx_contracts()->n_contracts, 0);
    CHECK_EQ_U64(test, cfx_contracts()->n_rejected, 9);
}

static void t_a_period_start_is_a_first_day_and_needs_summarised_time(ctest_t *test) {
    contracts_contract_t contract = cfx_summarised(CFX_BEN, "2026-10-15", "2026-11");
    CHECK(test, cfx_open());
    contract.period_start_day += 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = part_time();
    contract.period_start_day = cfx_month("2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = cfx_contract(CFX_ANA, CONTRACTS_OWNER, "2025-03-01", 0);
    contract.reference_months = 1;
    contract.period_start_day = cfx_month("2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_FIELD);
    contract = cfx_summarised(CFX_BEN, "2026-10-15", "2026-11");
    CHECK_EQ_U64(test, put_outcome(&contract), CFX_ACCEPTED);
}

static void t_days_out_of_range_or_reversed_are_bad_date(ctest_t *test) {
    contracts_contract_t base = part_time(), contract;
    CHECK(test, cfx_open());
    contract = base, contract.start_day = 0;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_DATE);
    contract = base, contract.end_day = contract.start_day - 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_DATE);
    contract = base, contract.register_day = CONTRACTS_DAY_MAX + 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_DATE);
    contract = base, contract.medical_day = 5;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_BAD_DATE);
    contract = base, contract.end_day = contract.start_day;
    CHECK_EQ_U64(test, put_outcome(&contract), CFX_ACCEPTED);
}

static void t_an_unknown_person_contract_or_position_is_unknown(ctest_t *test) {
    contracts_contract_t base = part_time(), contract;
    CHECK(test, cfx_open());
    contract = base, contract.person = 99;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_UNKNOWN);
    contract = base, contract.contract = 7;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_UNKNOWN);
    contract = base, contract.position = 9;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_UNKNOWN);
    contract = base, contract.position = CFX_BAR;
    CHECK_EQ_U64(test, put_outcome(&contract), CFX_ACCEPTED);
}

static void t_a_refusal_carries_the_id_command_reason_and_person(ctest_t *test) {
    contracts_contract_t contract = part_time();
    contracts_rejected_t rejected;
    CHECK(test, cfx_open());
    contract.contract = 7;
    CHECK_EQ_U64(test, cfx_send(CONTRACTS_PUT, &contract, sizeof contract), 1);
    rejected = cfx_rejected(cfx_last());
    CHECK_EQ_U64(test, rejected.id, 7);
    CHECK_EQ_U64(test, rejected.command, CONTRACTS_PUT);
    CHECK_EQ_U64(test, rejected.reason, CONTRACTS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, rejected.person, CFX_BEN);
    CHECK_EQ_U64(test, rejected.reserved2, 0);
}

static void t_the_person_of_a_contract_cannot_change(ctest_t *test) {
    contracts_contract_t contract = part_time();
    CHECK(test, cfx_open());
    CHECK(test, cfx_put(&contract));
    contract.contract = 1;
    contract.person = CFX_CAI;
    CHECK_EQ_U64(test, put_outcome(&contract), CONTRACTS_REJECT_FIXED);
}

static void t_an_equal_contract_changes_nothing_and_a_change_keeps_the_id(ctest_t *test) {
    contracts_contract_t contract = part_time();
    CHECK(test, cfx_open());
    CHECK(test, cfx_put(&contract));
    contract.contract = 1;
    CHECK_EQ_U64(test, put_outcome(&contract), CFX_NOTHING);
    contract.end_day = cfx_day("2027-03-31");
    CHECK_EQ_U64(test, put_outcome(&contract), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_contracts, 1);
    CHECK_EQ_I64(test, contracts_get(cfx_contracts(), 1)->end_day, cfx_day("2027-03-31"));
}

static void t_two_employment_records_of_one_person_cannot_share_a_day(ctest_t *test) {
    contracts_contract_t first = part_time();
    contracts_contract_t second = cfx_contract(CFX_BEN, CONTRACTS_FULL_TIME, "2026-12-31", 480);
    CHECK(test, cfx_open());
    first.end_day = cfx_day("2026-12-31");
    CHECK(test, cfx_put(&first));
    CHECK_EQ_U64(test, put_outcome(&second), CONTRACTS_REJECT_OVERLAP);
    second.start_day = cfx_day("2027-01-01");
    CHECK_EQ_U64(test, put_outcome(&second), CFX_ACCEPTED);
    second = cfx_contract(CFX_BEN, CONTRACTS_OWNER, "2026-01-01", 0);
    CHECK_EQ_U64(test, put_outcome(&second), CONTRACTS_REJECT_OVERLAP);
    second = cfx_contract(CFX_BEN, CONTRACTS_CIVIL, "2026-11-01", 0);
    CHECK_EQ_U64(test, put_outcome(&second), CFX_ACCEPTED);
}

static void t_the_sixty_fifth_contract_is_full(ctest_t *test) {
    contracts_contract_t civil = cfx_contract(CFX_EVA, CONTRACTS_CIVIL, "2026-01-01", 0);
    int index;
    bool all = true;
    CHECK(test, cfx_open());
    for (index = 0; index < CONTRACTS_CAP; index++) {
        civil.start_day = cfx_day("2026-01-01") + index;
        all = all && cfx_put(&civil);
    }
    CHECK(test, all);
    civil.start_day = cfx_day("2027-01-01");
    CHECK_EQ_U64(test, put_outcome(&civil), CONTRACTS_REJECT_FULL);
    civil.contract = CONTRACTS_CAP;
    CHECK_EQ_U64(test, put_outcome(&civil), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_contracts, CONTRACTS_CAP);
}

static void t_a_role_is_set_once_and_checked(ctest_t *test) {
    CHECK(test, cfx_open());
    CHECK_EQ_U64(test, role_outcome(CFX_BAR, CONTRACTS_ROLE_NONE), CFX_NOTHING);
    CHECK_EQ_U64(test, role_outcome(CFX_BAR, CONTRACTS_ROLE_BAR), CFX_ACCEPTED);
    CHECK_EQ_U64(test, role_outcome(CFX_BAR, CONTRACTS_ROLE_BAR), CFX_NOTHING);
    CHECK_EQ_U64(test, role_outcome(CFX_BAR, 3), CONTRACTS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, role_outcome(9, CONTRACTS_ROLE_DOOR), CONTRACTS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, role_outcome(0, CONTRACTS_ROLE_DOOR), CONTRACTS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, role_outcome(CFX_DOOR, CONTRACTS_ROLE_DOOR), CFX_ACCEPTED);
    CHECK_EQ_U64(test, contracts_role(cfx_contracts(), CFX_BAR), CONTRACTS_ROLE_BAR);
    CHECK_EQ_U64(test, contracts_role(cfx_contracts(), CFX_DOOR), CONTRACTS_ROLE_DOOR);
    CHECK_EQ_U64(test, contracts_role(cfx_contracts(), CFX_DJ), CONTRACTS_ROLE_NONE);
    CHECK_EQ_U64(test, role_outcome(CFX_BAR, CONTRACTS_ROLE_NONE), CFX_ACCEPTED);
    CHECK_EQ_U64(test, contracts_role(cfx_contracts(), CFX_BAR), CONTRACTS_ROLE_NONE);
}

static void t_a_role_with_reserved_bytes_is_bad_field(ctest_t *test) {
    contracts_role_t record;
    CHECK(test, cfx_open());
    memset(&record, 0, sizeof record);
    record.position = CFX_BAR;
    record.role = CONTRACTS_ROLE_BAR;
    record.reserved[5] = 1;
    CHECK_EQ_U64(test, cfx_outcome(CONTRACTS_PUT_ROLE, &record, sizeof record, CONTRACTS_ROLE_SET),
                 CONTRACTS_REJECT_BAD_FIELD);
}

static void t_the_contract_selectors_find_the_contract_of_a_day(ctest_t *test) {
    contracts_contract_t first = part_time(), civil = cfx_contract(CFX_BEN, CONTRACTS_CIVIL, "2026-09-01", 0);
    const contracts_contract_t *listed[4];
    CHECK(test, cfx_open());
    first.end_day = cfx_day("2026-12-31");
    CHECK(test, cfx_put(&civil));
    CHECK(test, cfx_put(&first));
    CHECK_EQ_U64(test, contracts_list(cfx_contracts(), listed, 4), 2);
    CHECK_EQ_U64(test, listed[1]->kind, CONTRACTS_PART_TIME);
    CHECK_EQ_U64(test, contracts_of(cfx_contracts(), CFX_BEN, cfx_day("2026-11-02"))->kind, CONTRACTS_PART_TIME);
    CHECK_EQ_U64(test, contracts_of(cfx_contracts(), CFX_BEN, cfx_day("2027-01-02"))->kind, CONTRACTS_CIVIL);
    CHECK(test, contracts_of(cfx_contracts(), CFX_BEN, cfx_day("2026-08-31")) == NULL);
    CHECK(test, contracts_declared(cfx_contracts(), CFX_BEN, cfx_day("2026-12-31")));
    CHECK(test, !contracts_declared(cfx_contracts(), CFX_BEN, cfx_day("2027-01-01")));
    CHECK(test, !contracts_declared(cfx_contracts(), CFX_CAI, cfx_day("2026-11-02")));
}

CTEST_SUITE("contracts_react",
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
    {"the_sixty_fifth_contract_is_full", t_the_sixty_fifth_contract_is_full},
    {"a_role_is_set_once_and_checked", t_a_role_is_set_once_and_checked},
    {"a_role_with_reserved_bytes_is_bad_field", t_a_role_with_reserved_bytes_is_bad_field},
    {"the_contract_selectors_find_the_contract_of_a_day", t_the_contract_selectors_find_the_contract_of_a_day})
