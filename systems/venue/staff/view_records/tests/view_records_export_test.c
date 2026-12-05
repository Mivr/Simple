#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static const char kScheduleHeader[] = "person;contract;date;start;end;position;worked;night;converted;approved_on\n";
static const char kHoursHeader[] = "person;contract;date;start;end;confirmed;worked;night;converted\n";
static const char kPeriodsHeader[] = "person;contract;period_from;period_to;norm;worked;night;converted;difference;findings\n";

static bool two_contracts(uint8_t reference_months) {
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-01-01", 0);
    part.reference_months = reference_months;
    if (reference_months != 0) part.period_start_day = rb_day("2026-12-01");
    return rb_contract(&part) && rb_contract(&owner);
}

static bool friday_rows(void) {
    rb_row_spec fixed = {RB_FRI, RB_BARMAN, 1, STAFF_ROW_TIMES_FIXED, RB_ALEX};
    rb_row_spec next = {RB_FRI2, RB_BARMAN, 1, 0, RB_ALEX};
    rb_row_spec owner = {RB_FRI, RB_BARMAN, 2, 0, RB_SAM};
    rb_row_spec stranger = {RB_FRI, RB_HOST, 1, 0, RB_KIM};
    return rb_row(&fixed) && rb_row(&next) && rb_row(&owner) && rb_row(&stranger);
}

static bool approved_month(void) {
    staff_schedule_row rows[2];
    rows[0] = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    rows[1] = rb_schedule_row("2026-12-04", 21, 360, RB_SAM);
    rows[1].slot = 2;
    return rb_approval(rb_day("2026-12-01"), rows, 2);
}

static bool export_scene(uint8_t reference_months) {
    return rb_scene() && two_contracts(reference_months) && friday_rows() && approved_month() && rb_publish();
}

static void t_a_month_without_approval_exports_the_header_and_not_approved(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-11-01", 0);
    char expected[200];
    CHECK(test, export_scene(0));
    (void)snprintf(expected, sizeof expected, "%snot approved\n", kScheduleHeader);
    CHECK(test, rb_says(&answered, "", expected));
}

static void t_the_approved_rows_are_exported_with_their_hours(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    char expected[400];
    CHECK(test, export_scene(0));
    (void)snprintf(expected, sizeof expected,
                   "%sAlex Example;1;2026-12-04;21:00;03:00;barman;6:00;5:00;6:43;\n"
                   "Sam Sample;2;2026-12-04;21:00;03:00;barman;6:00;5:00;6:43;\n",
                   kScheduleHeader);
    CHECK(test, rb_says(&answered, "", expected));
}

static void t_the_approved_rows_end_with_the_day_of_the_approval(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    static char expected[400];
    CHECK(test, rb_scene() && two_contracts(0) && friday_rows() && approved_month());
    rb_book()->approved_on[0] = rb_day("2026-11-28");
    CHECK(test, rb_publish());
    (void)snprintf(expected, sizeof expected,
                   "%sAlex Example;1;2026-12-04;21:00;03:00;barman;6:00;5:00;6:43;2026-11-28\n"
                   "Sam Sample;2;2026-12-04;21:00;03:00;barman;6:00;5:00;6:43;2026-11-28\n",
                   kScheduleHeader);
    CHECK(test, rb_says(&answered, "", expected));
}

static void t_a_day_of_approval_outside_the_calendar_is_clamped(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    CHECK(test, rb_scene() && two_contracts(0) && friday_rows() && approved_month());
    rb_book()->approved_on[0] = INT32_MAX;
    CHECK(test, rb_publish());
    CHECK(test, rb_contains(&answered, ";6:43;2199-12-31\n"));
    rb_book()->approved_on[0] = -1;
    CHECK(test, rb_publish());
    CHECK(test, rb_contains(&answered, ";6:43;1970-01-01\n"));
}

static void t_the_hours_are_exported_from_the_recorded_shifts(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    static char expected[800];
    CHECK(test, export_scene(1));
    (void)snprintf(expected, sizeof expected,
                   "%sAlex Example;1;2026-12-04;22:00;05:00;yes;6:30;6:30;7:26\n"
                   "Alex Example;1;2026-12-11;21:00;06:00;planned;8:30;8:00;9:39\n"
                   "Sam Sample;2;2026-12-04;21:00;06:00;planned;9:00;8:00;10:09\n"
                   "%sAlex Example;1;2026-12-01;2026-12-31;80:00;15:00;14:30;17:05;-62:55;"
                   "TIMES_NOT_CONFIRMED\n",
                   kHoursHeader, kPeriodsHeader);
    CHECK(test, rb_says_at(&answered, rb_local("2026-12-20", 12, 0), expected));
}

static void t_a_person_without_a_contract_is_not_in_the_hours(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    CHECK(test, export_scene(0));
    CHECK(test, !rb_contains(&answered, "Kim Sample"));
    CHECK(test, rb_contains(&answered, "Sam Sample;2;2026-12-04"));
}

static void t_no_summarised_contract_leaves_the_periods_header_alone(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-11-01", 0);
    char expected[200];
    CHECK(test, export_scene(0));
    (void)snprintf(expected, sizeof expected, "%s%s", kHoursHeader, kPeriodsHeader);
    CHECK(test, rb_says(&answered, "", expected));
}

static void t_a_two_month_period_is_one_row_for_the_first_month(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    part.reference_months = 2;
    part.period_start_day = rb_day("2026-12-01");
    CHECK(test, rb_scene() && rb_contract(&part) && rb_publish());
    CHECK(test, rb_contains(&answered, "Alex Example;1;2026-12-01;2027-01-31;"));
}

static void t_the_time_of_the_step_hides_findings_that_are_not_due(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    CHECK(test, export_scene(1));
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-02", 12, 0), false) == EVTEST_OK);
    CHECK(test, rb_last_ends_with("-62:55;\n"));
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK);
    CHECK(test, rb_last_ends_with("-62:55;TIMES_NOT_CONFIRMED\n"));
}

static void t_the_rules_of_a_person_are_named_in_the_order_of_their_numbers(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    part.reference_months = 1;
    part.period_start_day = rb_day("2026-12-01");
    part.register_day = 0;
    CHECK(test, rb_scene() && rb_contract(&part) && friday_rows() && rb_publish());
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-20", 12, 0), false) == EVTEST_OK);
    CHECK(test, rb_last_ends_with(";NOT_REGISTERED TIMES_NOT_CONFIRMED\n"));
}

static bool comes_before(const char *shown, const char *first, const char *second) {
    const char *at_first = shown == NULL ? NULL : strstr(shown, first);
    const char *at_second = shown == NULL ? NULL : strstr(shown, second);
    return at_first != NULL && at_second != NULL && at_first < at_second;
}

static void t_the_shifts_of_a_person_are_listed_by_their_start(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    rb_row_spec later = {RB_FRI2, RB_BARMAN, 1, 0, RB_SAM};
    rb_row_spec earlier = {RB_FRI, RB_BARMAN, 1, 0, RB_SAM};
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-01-01", 0);
    char first[40];
    char second[40];
    const char *shown;
    bool is_error = false;
    CHECK(test, rb_scene() && rb_contract(&owner) && rb_row(&later) && rb_row(&earlier) && rb_publish());
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    shown = rb_text(&is_error);
    (void)snprintf(first, sizeof first, "Sam Sample;1;2026-12-04;");
    (void)snprintf(second, sizeof second, "Sam Sample;1;2026-12-11;");
    CHECK(test, comes_before(shown, first, second));
}

static void t_a_shift_before_the_contract_started_is_not_in_the_hours(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-12-08", 0);
    rb_row_spec early = {RB_FRI, RB_BARMAN, 1, 0, RB_SAM};
    rb_row_spec late = {RB_FRI2, RB_BARMAN, 1, 0, RB_SAM};
    CHECK(test, rb_scene() && rb_contract(&owner) && rb_row(&early) && rb_row(&late) && rb_publish());
    CHECK(test, !rb_contains(&answered, "Sam Sample;;2026-12-04;") && !rb_contains(&answered, "Sam Sample;1;2026-12-04;"));
    CHECK(test, rb_contains(&answered, "Sam Sample;1;2026-12-11;"));
}

static void t_a_finding_of_tonight_is_not_shown_until_the_night_is_over(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    CHECK(test, export_scene(1));
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-11", 12, 0), false) == EVTEST_OK);
    CHECK(test, rb_last_ends_with("-62:55;\n"));
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-12", 12, 0), false) == EVTEST_OK);
    CHECK(test, rb_last_ends_with("-62:55;TIMES_NOT_CONFIRMED\n"));
}

static void t_shifts_that_start_together_are_listed_by_position_first(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-01-01", 0);
    rb_row_spec friday = {RB_FRI, RB_BARMAN, 1, STAFF_ROW_TIMES_FIXED, RB_SAM};
    rb_row_spec lounge = {RB_LOUNGE, RB_DJ, 1, STAFF_ROW_TIMES_FIXED, RB_SAM};
    const char *shown;
    bool is_error = false;
    CHECK(test, rb_scene() && rb_contract(&owner) && rb_row_timed(&friday, 60, 0, -1) && rb_row_timed(&lounge, 0, 0, -1));
    CHECK(test, rb_publish() && rb_deliver(&answered, "", rb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    shown = rb_text(&is_error);
    CHECK(test, comes_before(shown, "2026-12-04;23:00;05:00;", "2026-12-04;23:00;03:00;"));
}

static void t_two_contracts_of_a_person_are_summed_each_on_its_own_nights(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    staff_contract first = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    staff_contract second = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-12-08", 240);
    first.end_day = rb_day("2026-12-07");
    first.reference_months = 1;
    first.period_start_day = rb_day("2026-12-01");
    second.reference_months = 1;
    second.period_start_day = rb_day("2026-12-01");
    CHECK(test, rb_scene() && rb_contract(&first) && rb_contract(&second) && friday_rows() && rb_publish());
    CHECK(test, rb_contains(&answered, "Alex Example;1;2026-12-01;2026-12-31;"));
    CHECK(test, rb_contains(&answered, ";6:30;6:30;7:26;"));
    CHECK(test, rb_contains(&answered, "Alex Example;2;2026-12-01;2026-12-31;"));
    CHECK(test, rb_contains(&answered, ";8:30;8:00;9:39;"));
}

CTEST_SUITE("view_records_export",
            {"a_month_without_approval_exports_the_header_and_not_approved", t_a_month_without_approval_exports_the_header_and_not_approved},
            {"the_approved_rows_are_exported_with_their_hours", t_the_approved_rows_are_exported_with_their_hours},
            {"the_approved_rows_end_with_the_day_of_the_approval", t_the_approved_rows_end_with_the_day_of_the_approval},
            {"a_day_of_approval_outside_the_calendar_is_clamped", t_a_day_of_approval_outside_the_calendar_is_clamped},
            {"the_hours_are_exported_from_the_recorded_shifts", t_the_hours_are_exported_from_the_recorded_shifts},
            {"a_person_without_a_contract_is_not_in_the_hours", t_a_person_without_a_contract_is_not_in_the_hours},
            {"no_summarised_contract_leaves_the_periods_header_alone", t_no_summarised_contract_leaves_the_periods_header_alone},
            {"the_shifts_of_a_person_are_listed_by_their_start", t_the_shifts_of_a_person_are_listed_by_their_start},
            {"a_shift_before_the_contract_started_is_not_in_the_hours", t_a_shift_before_the_contract_started_is_not_in_the_hours},
            {"a_finding_of_tonight_is_not_shown_until_the_night_is_over", t_a_finding_of_tonight_is_not_shown_until_the_night_is_over},
            {"shifts_that_start_together_are_listed_by_position_first", t_shifts_that_start_together_are_listed_by_position_first},
            {"two_contracts_of_a_person_are_summed_each_on_its_own_nights", t_two_contracts_of_a_person_are_summed_each_on_its_own_nights},
            {"a_two_month_period_is_one_row_for_the_first_month", t_a_two_month_period_is_one_row_for_the_first_month},
            {"the_time_of_the_step_hides_findings_that_are_not_due", t_the_time_of_the_step_hides_findings_that_are_not_due},
            {"the_rules_of_a_person_are_named_in_the_order_of_their_numbers",
             t_the_rules_of_a_person_are_named_in_the_order_of_their_numbers})
