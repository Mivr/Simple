#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static staff_answered_records approve_answer(uint8_t outcome, uint32_t shifts, uint32_t minutes) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_APPROVE_SCHEDULE, outcome);
    answered.month_day = rb_day("2026-12-01");
    answered.person = RB_ALEX;
    answered.shifts = shifts;
    answered.minutes = minutes;
    return answered;
}

static bool alex_works_friday(uint8_t register_given) {
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    rb_row_spec row = {RB_FRI, RB_BARMAN, 1, STAFF_ROW_TIMES_FIXED, RB_ALEX};
    if (register_given == 0) part.register_day = 0;
    return rb_scene() && rb_contract(&part) && rb_row(&row) && rb_publish();
}

static void t_an_approval_tells_the_shifts_and_the_hours(ctest_t *test) {
    staff_answered_records many = approve_answer(STAFF_OUTCOME_CHANGED, 14, 6210);
    staff_answered_records one = approve_answer(STAFF_OUTCOME_CHANGED, 1, 480);
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&many, "", "Approved the schedule of 2026-12: 14 shifts, 103:30 planned.\n"));
    CHECK(test, rb_says(&one, "", "Approved the schedule of 2026-12: 1 shift, 8:00 planned.\n"));
}

static void t_an_approval_after_the_month_started_says_so(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_CHANGED, 2, 600);
    answered.late = 1;
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&answered, "", "Approved the schedule of 2026-12: 2 shifts, 10:00 planned.\n"
                                       "Approved after the month started.\n"));
}

static void t_an_approval_of_no_shift_tells_zero_shifts_and_no_hours(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_CHANGED, 0, 0);
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&answered, "", "Approved the schedule of 2026-12: 0 shifts, 0:00 planned.\n"));
}

static void t_a_schedule_that_breaks_blocking_rules_lists_them(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_REFUSED, 0, 0);
    CHECK(test, alex_works_friday(1));
    CHECK(test, rb_says(&answered, "",
                        "Refused: the schedule of 2026-12 breaks 1 rule; nothing approved.\n"
                        "- SHIFT_TOO_LONG Alex Example (1) Fri 2026-12-04 (rule 1)\n"));
}

static void t_two_rules_are_counted_and_each_finding_is_listed(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_REFUSED, 0, 0);
    CHECK(test, alex_works_friday(0));
    CHECK(test, rb_starts_with(&answered, "Refused: the schedule of 2026-12 breaks 2 rules; nothing approved.\n- "));
    CHECK(test, rb_contains(&answered, "- SHIFT_TOO_LONG Alex Example (1) Fri 2026-12-04 (rule 1)\n"));
    CHECK(test, rb_contains(&answered, "- NOT_REGISTERED Alex Example (1) Fri 2026-12-04 (rule 9)\n"));
}

static void t_a_month_with_no_planned_shift_of_a_declared_person(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_REFUSED, 0, 0);
    CHECK(test, rb_scene());
    CHECK(test, rb_says(&answered, "", "Refused: 2026-12 has no planned shift of a declared person; nothing approved.\n"));
}

static void t_shifts_that_changed_while_approving_are_told(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_REFUSED, 0, 0);
    staff_answered_records staging = approve_answer(STAFF_OUTCOME_REFUSED, 0, 0);
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 600);
    rb_row_spec row = {RB_FRI, RB_BARMAN, 1, STAFF_ROW_TIMES_FIXED, RB_ALEX};
    staging.reason = STAFF_CONTRACT_REASON_STAGING;
    CHECK(test, rb_scene() && rb_contract(&part) && rb_row(&row) && rb_publish());
    CHECK(test, rb_says(&answered, "", "Not approved: the shifts changed while approving; call again.\n"));
    CHECK(test, rb_says(&staging, "", "Not approved: the shifts changed while approving; call again.\n"));
}

static void t_a_module_refusal_is_told_with_the_words_of_its_reason(ctest_t *test) {
    static const struct {
        uint8_t reason;
        const char *text;
    } rows[] = {
        {STAFF_CONTRACT_REASON_BAD_FIELD, "Refused: the schedule is not valid (a field outside its limits); nothing approved.\n"},
        {STAFF_CONTRACT_REASON_BAD_DATE, "Refused: the dates are not valid (end_date before start_date, or a day outside its range); "
                                         "nothing approved.\n"},
        {STAFF_CONTRACT_REASON_UNKNOWN, "Refused: the person, contract or position is not known; nothing approved.\n"},
        {STAFF_CONTRACT_REASON_FIXED, "Refused: the person of a contract cannot change; add a new contract. Nothing approved.\n"},
        {STAFF_CONTRACT_REASON_OVERLAP, "Refused: the change is not valid (reason 4); nothing approved.\n"},
        {STAFF_CONTRACT_REASON_FULL, "Refused: the schedule store is full (240 approvals, 8192 rows); nothing approved.\n"}};
    CHECK(test, rb_scene());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        staff_answered_records answered = approve_answer(STAFF_OUTCOME_REFUSED, 0, 0);
        answered.reason = rows[index].reason;
        CHECK(test, rb_says(&answered, "", rows[index].text));
    }
}

static void t_a_month_that_is_not_a_first_day_is_not_recorded(ctest_t *test) {
    staff_answered_records answered = approve_answer(STAFF_OUTCOME_CHANGED, 1, 1);
    answered.month_day = rb_day("2026-12-02");
    CHECK(test, rb_scene());
    CHECK(test, rb_says_error(&answered, "", "Not approved: the change could not be recorded.\n"));
}

static void t_a_finding_that_does_not_block_is_not_listed(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_APPROVE_SCHEDULE, STAFF_OUTCOME_REFUSED);
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    rb_row_spec row = {RB_FRI, RB_BARMAN, 1, 0, RB_ALEX};
    answered.month_day = rb_day("2026-12-01");
    CHECK(test, rb_scene() && rb_contract(&part) && rb_row(&row) && rb_publish());
    CHECK(test, rb_says(&answered, "",
                        "Refused: the schedule of 2026-12 breaks 1 rule; nothing approved.\n"
                        "- SHIFT_TOO_LONG Alex Example (1) Fri 2026-12-04 (rule 1)\n"));
}

CTEST_SUITE("view_records_approve",
            {"an_approval_tells_the_shifts_and_the_hours", t_an_approval_tells_the_shifts_and_the_hours},
            {"an_approval_after_the_month_started_says_so", t_an_approval_after_the_month_started_says_so},
            {"an_approval_of_no_shift_tells_zero_shifts_and_no_hours", t_an_approval_of_no_shift_tells_zero_shifts_and_no_hours},
            {"a_finding_that_does_not_block_is_not_listed", t_a_finding_that_does_not_block_is_not_listed},
            {"a_schedule_that_breaks_blocking_rules_lists_them", t_a_schedule_that_breaks_blocking_rules_lists_them},
            {"two_rules_are_counted_and_each_finding_is_listed", t_two_rules_are_counted_and_each_finding_is_listed},
            {"a_month_with_no_planned_shift_of_a_declared_person", t_a_month_with_no_planned_shift_of_a_declared_person},
            {"shifts_that_changed_while_approving_are_told", t_shifts_that_changed_while_approving_are_told},
            {"a_module_refusal_is_told_with_the_words_of_its_reason", t_a_module_refusal_is_told_with_the_words_of_its_reason},
            {"a_month_that_is_not_a_first_day_is_not_recorded", t_a_month_that_is_not_a_first_day_is_not_recorded})
