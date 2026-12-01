#include "ctest/ctest.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum { ANA = 1, BAR_A = 2, CAI = 3, DEE = 4 };

static const char k_approved[] = "Approved the schedule of 2026-11: 2 shifts, 15:00 planned.\n";
static const char k_month[] = "{\"month\":\"2026-11\"}";
static const char k_schedule_part[] = "{\"month\":\"2026-11\",\"part\":\"schedule\"}";
static const char k_hours_part[] = "{\"month\":\"2026-11\",\"part\":\"hours\"}";
static const char k_schedule_header[] = "person;contract;date;start;end;position;worked;night;converted;approved_on";

static bool shift(unsigned event, const char *night, uint32_t person, bool fixed) {
    ltfx_shift_t record = {event, night, 22, 0, 480, LTFX_BAR, person, fixed};
    return ltfx_shift(&record);
}

static bool world(void) {
    contracts_contract_t contract = ltfx_contract(BAR_A, CONTRACTS_PART_TIME, "2026-10-01", 240);
    contract.reference_months = 1;
    contract.period_start_day = ltfx_day("2026-11-01");
    if (!ltfx_open(ltfx_local("2026-10-28", 18, 0)) || ltfx_person("Ana Petrova", "ana@example.test") != ANA) {
        return false;
    }
    if (ltfx_person("Bar A", "bar-a@example.test") != BAR_A || ltfx_person("Cai Sample", "cai@example.test") != CAI) {
        return false;
    }
    ltfx_set_caller(ANA);
    return ltfx_put(&contract) && shift(1, "2026-11-06", BAR_A, true) && shift(2, "2026-11-13", BAR_A, false) &&
           shift(3, "2026-11-07", CAI, true);
}

static void t_an_approval_stages_the_rows_then_approves(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("approve_schedule", k_month), k_approved);
    CHECK_EQ_U64(test, ltfx_submits(), 2);
    CHECK_EQ_U64(test, ltfx_submitted(0), CONTRACTS_PUT_PLANNED);
    CHECK_EQ_U64(test, ltfx_submitted(1), CONTRACTS_APPROVE);
    CHECK(test, contracts_approval(ltfx_contracts(), ltfx_day("2026-11-01")) != NULL);
    CHECK_EQ_U64(test, contracts_approval(ltfx_contracts(), ltfx_day("2026-11-01"))->person, ANA);
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"person\":2}"), 1),
                 "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; unchanged since.");
}

static void t_an_approval_after_the_month_started_is_late(ctest_t *test) {
    CHECK(test, world());
    ltfx_set_now(ltfx_local("2026-11-03", 9, 0));
    CHECK_EQ_STR(test, ltfx_ok("approve_schedule", k_month),
                 "Approved the schedule of 2026-11: 2 shifts, 15:00 planned.\nApproved after the month started.\n");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"person\":2}"), 1),
                 "Schedule 2026-11: approved 2026-11-03 by Ana Petrova (after the month started); unchanged since.");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"person\":2}"), 9),
                 "Findings: APPROVED_LATE 2026-11 (rule 14).");
}

static void t_a_month_without_declared_shifts_is_refused(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", "{\"month\":\"2026-12\"}"),
                 "Refused: 2026-12 has no planned shift of a declared person; nothing approved.\n");
    CHECK_EQ_U64(test, ltfx_submits(), 0);
}

static void t_refusals_while_approving_print_their_words(ctest_t *test) {
    CHECK(test, world());
    ltfx_forge_rejection(CONTRACTS_APPROVE, CONTRACTS_REJECT_STAGING);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month),
                 "Not approved: the shifts changed while approving; call again.\n");
    ltfx_forge_rejection(CONTRACTS_PUT_PLANNED, CONTRACTS_REJECT_STAGING);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month),
                 "Not approved: the shifts changed while approving; call again.\n");
    ltfx_forge_rejection(CONTRACTS_APPROVE, CONTRACTS_REJECT_FULL);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month),
                 "Refused: the schedule store is full (240 approvals, 8192 rows); nothing approved.\n");
    ltfx_forge_rejection(CONTRACTS_PUT_PLANNED, CONTRACTS_REJECT_UNKNOWN);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month),
                 "Refused: the person, contract or position is not known; nothing approved.\n");
    ltfx_forge_rejection(CONTRACTS_APPROVE, CONTRACTS_REJECT_BAD_DATE);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month),
                 "Refused: the dates are not valid (end_date before start_date, or a day outside its range); nothing "
                 "approved.\n");
    CHECK(test, contracts_approval(ltfx_contracts(), ltfx_day("2026-11-01")) == NULL);
}

static void t_an_approval_by_nobody_is_refused_by_the_reactor(ctest_t *test) {
    CHECK(test, world());
    ltfx_set_caller(0);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month),
                 "Refused: the schedule is not valid (a field outside its limits); nothing approved.\n");
}

static void t_a_failed_submit_approves_nothing(ctest_t *test) {
    CHECK(test, world());
    ltfx_fail_submit(1);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month), "Not approved: the change could not be recorded.\n");
    ltfx_fail_submit(2);
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", k_month), "Not approved: the change could not be recorded.\n");
    CHECK(test, contracts_approval(ltfx_contracts(), ltfx_day("2026-11-01")) == NULL);
    CHECK_EQ_STR(test, ltfx_ok("approve_schedule", k_month), k_approved);
}

static void t_the_schedule_export_keeps_the_approved_rows_after_a_change(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("approve_schedule", k_month), k_approved);
    CHECK(test, shift(4, "2026-11-20", BAR_A, true));
    ltfx_set_now(ltfx_local("2026-12-02", 10, 0));
    CHECK_EQ_STR(test, ltfx_ok("export_schedule", k_schedule_part),
                 "person;contract;date;start;end;position;worked;night;converted;approved_on\n"
                 "Bar A;1;2026-11-06;22:00;06:00;Bar;7:30;7:30;8:34;2026-10-28\n"
                 "Bar A;1;2026-11-13;22:00;06:00;Bar;7:30;7:30;8:34;2026-10-28\n");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"person\":2}"), 1),
                 "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; changed since approval.");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("export_schedule", "{\"month\":\"2026-11\",\"part\":\"schedule\",\"offset\":1}"),
                                1),
                 "Bar A;1;2026-11-13;22:00;06:00;Bar;7:30;7:30;8:34;2026-10-28");
}

static void t_a_month_without_approval_exports_the_header_and_not_approved(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("export_schedule", k_schedule_part),
                 "person;contract;date;start;end;position;worked;night;converted;approved_on\nnot approved\n");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("export_schedule", k_schedule_part), 0), k_schedule_header);
}

static void t_the_hours_export_holds_declared_shifts_and_periods_only(ctest_t *test) {
    CHECK(test, world());
    ltfx_set_now(ltfx_local("2026-12-02", 10, 0));
    CHECK_EQ_STR(test, ltfx_ok("export_schedule", k_hours_part),
                 "person;contract;date;start;end;confirmed;worked;night;converted\n"
                 "Bar A;1;2026-11-06;22:00;06:00;yes;7:30;7:30;8:34\n"
                 "Bar A;1;2026-11-13;22:00;06:00;planned;7:30;7:30;8:34\n"
                 "person;contract;period_from;period_to;norm;worked;night;converted;difference;findings\n"
                 "Bar A;1;2026-11-01;2026-11-30;84:00;15:00;15:00;17:08;-66:52;BELOW_NORM TIMES_NOT_CONFIRMED\n");
    CHECK_EQ_STR(test, ltfx_ok("export_schedule", "{\"month\":\"2026-11\",\"part\":\"hours\",\"offset\":2}"),
                 "person;contract;date;start;end;confirmed;worked;night;converted\n"
                 "person;contract;period_from;period_to;norm;worked;night;converted;difference;findings\n"
                 "Bar A;1;2026-11-01;2026-11-30;84:00;15:00;15:00;17:08;-66:52;BELOW_NORM TIMES_NOT_CONFIRMED\n");
}

static void t_a_field_with_a_semicolon_is_quoted(ctest_t *test) {
    contracts_contract_t contract = ltfx_contract(DEE, CONTRACTS_FULL_TIME, "2026-10-01", 480);
    CHECK(test, world());
    CHECK_EQ_U64(test, ltfx_person("Dee; \"D\"", "dee@example.test"), DEE);
    CHECK(test, ltfx_put(&contract) && shift(5, "2026-11-10", DEE, true));
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("export_schedule", k_hours_part), 3),
                 "\"Dee; \"\"D\"\"\";2;2026-11-10;22:00;06:00;yes;7:30;7:30;8:34");
}

CTEST_SUITE("labourtool_schedule",
            {"an_approval_stages_the_rows_then_approves", t_an_approval_stages_the_rows_then_approves},
            {"an_approval_after_the_month_started_is_late", t_an_approval_after_the_month_started_is_late},
            {"a_month_without_declared_shifts_is_refused", t_a_month_without_declared_shifts_is_refused},
            {"refusals_while_approving_print_their_words", t_refusals_while_approving_print_their_words},
            {"an_approval_by_nobody_is_refused_by_the_reactor", t_an_approval_by_nobody_is_refused_by_the_reactor},
            {"a_failed_submit_approves_nothing", t_a_failed_submit_approves_nothing},
            {"the_schedule_export_keeps_the_approved_rows_after_a_change",
             t_the_schedule_export_keeps_the_approved_rows_after_a_change},
            {"a_month_without_approval_exports_the_header_and_not_approved",
             t_a_month_without_approval_exports_the_header_and_not_approved},
            {"the_hours_export_holds_declared_shifts_and_periods_only",
             t_the_hours_export_holds_declared_shifts_and_periods_only},
            {"a_field_with_a_semicolon_is_quoted", t_a_field_with_a_semicolon_is_quoted})
