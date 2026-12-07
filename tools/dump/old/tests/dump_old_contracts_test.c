#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/contracts/contracts.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { MONTH_NOVEMBER = 20758, MONTH_DECEMBER = 20788 };

static const char counts_empty[] =
    "contracts.counts contracts=0 approvals=0 rows=0 rejected=0 approvals_made=0 staged=0 staging_month=0";

static dump_old_rc print_contracts(void) {
    dump_old_writer *writer = fx_writer();
    dump_old_contracts(writer);
    return dump_old_status(writer);
}

static void approve_month(int32_t month, uint32_t rows, int64_t decided) {
    for (uint16_t index = 0; index < rows; index++) fx_planned(month, index, 1);
    fx_approval(month, rows, decided);
}

static void t_an_empty_book_dumps_its_counts_only(ctest_t *test) {
    dump_old_fx_reset();
    CHECK_EQ_I64(test, print_contracts(), DUMP_OLD_OK);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), counts_empty);
}

static void t_a_contract_line_holds_every_stored_field(ctest_t *test) {
    dump_old_fx_reset();
    fx_contract(1, CONTRACTS_FULL_TIME, 4);
    print_contracts();
    CHECK_EQ_STR(test, fx_line(0), "contracts.contract id=1 kind=2 reference_months=0 person=4 start_day=20687 end_day=0 "
                                   "daily_minutes=480 break_minutes=30 flags=0 register_day=20667 medical_day=20677 "
                                   "period_start_day=0 position=1");
    CHECK(test, fx_has("contracts.counts contracts=1 approvals=0 rows=0 rejected=0 approvals_made=0 staged=0 staging_month=0"));
}

static void t_contracts_print_by_number(ctest_t *test) {
    dump_old_fx_reset();
    fx_contract(1, CONTRACTS_FULL_TIME, 4);
    fx_contract(2, CONTRACTS_FULL_TIME, 5);
    print_contracts();
    CHECK(test, fx_ordered("contracts.contract id=1 ", "contracts.contract id=2 "));
    CHECK_EQ_U64(test, fx_count("contracts.contract "), 2);
}

static void t_roles_print_by_position_and_none_is_kept(ctest_t *test) {
    dump_old_fx_reset();
    fx_role(3, CONTRACTS_ROLE_DOOR);
    fx_role(1, CONTRACTS_ROLE_BAR);
    fx_role(1, CONTRACTS_ROLE_NONE);
    print_contracts();
    CHECK_EQ_STR(test, fx_line(0), "contracts.role position=1 role=0");
    CHECK_EQ_STR(test, fx_line(1), "contracts.role position=3 role=2");
}

static void t_an_approval_prints_with_its_rows_and_local_day(ctest_t *test) {
    dump_old_fx_reset();
    approve_month(MONTH_DECEMBER, 2, FX_FIRST_NIGHT);
    print_contracts();
    CHECK_EQ_STR(test, fx_line(0), "contracts.approval month=20788 person=1 shifts=2 minutes=900 hash=1311768467294899695 "
                                   "late=0 approved_on=20787");
    CHECK_EQ_STR(test, fx_line(1), "contracts.row month=20788 index=0 start=1796000000 end=1796028800 person=1 position=1 "
                                   "slot=1 event_first=1");
    CHECK_EQ_STR(test, fx_line(2), "contracts.row month=20788 index=1 start=1796086400 end=1796115200 person=1 position=1 "
                                   "slot=1 event_first=2");
    CHECK(test, fx_has("contracts.counts contracts=0 approvals=1 rows=2 rejected=0 approvals_made=1 staged=0 staging_month=0"));
}

static void t_a_late_approval_is_flagged(ctest_t *test) {
    dump_old_fx_reset();
    approve_month(MONTH_NOVEMBER, 1, FX_FIRST_NIGHT);
    print_contracts();
    CHECK_EQ_U64(test, fx_count("contracts.approval month=20758 person=1 shifts=1 minutes=450 "), 1);
    CHECK(test, strstr(fx_line(0), " late=1 approved_on=20787") != NULL);
}

static void t_approvals_print_by_month_with_their_own_rows(ctest_t *test) {
    dump_old_fx_reset();
    approve_month(MONTH_DECEMBER, 1, FX_FIRST_NIGHT);
    approve_month(MONTH_NOVEMBER, 2, FX_FIRST_NIGHT);
    print_contracts();
    CHECK(test, fx_ordered("contracts.approval month=20758 ", "contracts.row month=20758 index=0 "));
    CHECK(test, fx_ordered("contracts.row month=20758 index=1 ", "contracts.approval month=20788 "));
    CHECK_EQ_U64(test, fx_count("contracts.row "), 3);
}

static void t_staged_rows_print_until_an_approval_takes_them(ctest_t *test) {
    dump_old_fx_reset();
    fx_planned(MONTH_DECEMBER, 0, 2);
    fx_planned(MONTH_DECEMBER, 1, 2);
    print_contracts();
    CHECK_EQ_U64(test, fx_count("contracts.staged "), 2);
    CHECK(test, fx_has("contracts.staged index=1 start=1796086400 end=1796115200 person=2 position=1 slot=1 event_first=2"));
    CHECK(test, fx_has("contracts.counts contracts=0 approvals=0 rows=0 rejected=0 approvals_made=0 staged=2 staging_month=20788"));
}

static void t_rejected_facts_are_counted_not_listed(ctest_t *test) {
    dump_old_fx_reset();
    fx_contracts_rejected(1);
    fx_approval(MONTH_DECEMBER, 1, FX_FIRST_NIGHT);
    print_contracts();
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line(0), "contracts.counts contracts=0 approvals=0 rows=0 rejected=2 approvals_made=0 staged=0 staging_month=0");
}

static void t_a_missing_contracts_slice_fails_the_dump(ctest_t *test) {
    dump_old_fx_reset();
    fx_forget_slice(CLUB_SLICE_STAFF + 1);
    CHECK_EQ_I64(test, print_contracts(), DUMP_OLD_SLICE);
    CHECK_EQ_U64(test, dump_old_fx_line_count(), 0);
}

CTEST_SUITE("dump_old_contracts", {"an_empty_book_dumps_its_counts_only", t_an_empty_book_dumps_its_counts_only},
            {"a_contract_line_holds_every_stored_field", t_a_contract_line_holds_every_stored_field},
            {"contracts_print_by_number", t_contracts_print_by_number},
            {"roles_print_by_position_and_none_is_kept", t_roles_print_by_position_and_none_is_kept},
            {"an_approval_prints_with_its_rows_and_local_day", t_an_approval_prints_with_its_rows_and_local_day},
            {"a_late_approval_is_flagged", t_a_late_approval_is_flagged},
            {"approvals_print_by_month_with_their_own_rows", t_approvals_print_by_month_with_their_own_rows},
            {"staged_rows_print_until_an_approval_takes_them", t_staged_rows_print_until_an_approval_takes_them},
            {"rejected_facts_are_counted_not_listed", t_rejected_facts_are_counted_not_listed},
            {"a_missing_contracts_slice_fails_the_dump", t_a_missing_contracts_slice_fails_the_dump})
