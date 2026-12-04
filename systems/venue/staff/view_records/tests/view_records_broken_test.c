#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static const char kUnavailable[] = "the labour tools are not available.\n";
static const char kNotChanged[] = "Not changed: the change could not be recorded.\n";
static const char kNotApproved[] = "Not approved: the change could not be recorded.\n";

static bool broken_as(const staff_answered_records *answered, const char *tail, const char *expected) {
    bool is_error = false;
    const char *text;
    if (rb_deliver(answered, tail, rb_local("2026-12-01", 12, 0), true) != EVTEST_OK) return false;
    text = rb_text(&is_error);
    return is_error && text != NULL && strcmp(text, expected) == 0;
}

static bool broken_of(uint16_t tool, uint8_t outcome, const char *expected) {
    staff_answered_records answered = rb_answered(tool, outcome);
    answered.month_day = rb_day("2026-12-01");
    answered.part = STAFF_PART_SCHEDULE;
    answered.position = RB_BARMAN;
    answered.contract = 1;
    return broken_as(&answered, "", expected);
}

static void t_a_tool_the_records_view_does_not_answer_is_broken(ctest_t *test) {
    CHECK(test, rb_scene());
    CHECK(test, broken_of(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_SET_POSITION, STAFF_OUTCOME_CHANGED, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_GET_LABOUR_REPORT, STAFF_OUTCOME_READ, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_GET_STAFF_COVERAGE, STAFF_OUTCOME_READ, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOLS + 3, STAFF_OUTCOME_READ, kUnavailable));
}

static void t_an_outcome_a_read_tool_cannot_give_is_broken(ctest_t *test) {
    CHECK(test, rb_scene());
    CHECK(test, broken_of(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_CHANGED, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_REFUSED, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_EXPORT_SCHEDULE, STAFF_OUTCOME_REFUSED, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_EXPORT_SCHEDULE, STAFF_OUTCOME_CHANGED, kUnavailable));
}

static void t_an_outcome_a_write_tool_cannot_give_is_broken(ctest_t *test) {
    staff_contract owner = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-01-01", 0);
    CHECK(test, rb_scene() && rb_contract(&owner) && rb_publish());
    CHECK(test, broken_of(STAFF_TOOL_SET_CONTRACT, STAFF_OUTCOME_READ, kNotChanged));
    CHECK(test, broken_of(STAFF_TOOL_SET_ROLE, STAFF_OUTCOME_READ, kNotChanged));
    CHECK(test, broken_of(STAFF_TOOL_APPROVE_SCHEDULE, STAFF_OUTCOME_READ, kNotApproved));
    CHECK(test, broken_of(STAFF_TOOL_APPROVE_SCHEDULE, STAFF_OUTCOME_UNCHANGED, kNotApproved));
}

static void t_an_outcome_past_the_last_is_broken(ctest_t *test) {
    CHECK(test, rb_scene());
    CHECK(test, broken_of(STAFF_TOOL_SET_CONTRACT, STAFF_OUTCOME_BAD_ARGUMENTS + 1u, kNotChanged));
    CHECK(test, broken_of(STAFF_TOOL_LIST_CONTRACTS, 0, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_APPROVE_SCHEDULE, 255, kNotApproved));
}

static void t_bad_arguments_without_a_text_are_broken(ctest_t *test) {
    CHECK(test, rb_scene());
    CHECK(test, broken_of(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_BAD_ARGUMENTS, kUnavailable));
    CHECK(test, broken_of(STAFF_TOOL_SET_ROLE, STAFF_OUTCOME_BAD_ARGUMENTS, kNotChanged));
    CHECK(test, broken_of(STAFF_TOOL_APPROVE_SCHEDULE, STAFF_OUTCOME_BAD_ARGUMENTS, kNotApproved));
}

static void t_an_export_of_no_part_or_no_month_is_broken(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(0, "2026-12-01", 0);
    staff_answered_records third = rb_export_answer(STAFF_PART_HOURS + 1u, "2026-12-01", 0);
    staff_answered_records day = rb_export_answer(STAFF_PART_HOURS, "2026-12-02", 0);
    staff_answered_records old = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    old.month_day = 0;
    CHECK(test, rb_scene());
    CHECK(test, broken_as(&answered, "", kUnavailable) && broken_as(&third, "", kUnavailable));
    CHECK(test, broken_as(&day, "", kUnavailable) && broken_as(&old, "", kUnavailable));
}

static void t_an_approval_of_a_month_that_is_not_a_first_day_is_broken(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_APPROVE_SCHEDULE, STAFF_OUTCOME_REFUSED);
    answered.month_day = rb_day("2026-12-15");
    CHECK(test, rb_scene());
    CHECK(test, broken_as(&answered, "", kNotApproved));
    answered.month_day = INT32_MIN;
    CHECK(test, broken_as(&answered, "", kNotApproved));
}

static void t_a_contract_the_book_does_not_hold_is_broken(ctest_t *test) {
    CHECK(test, rb_scene());
    CHECK(test, broken_of(STAFF_TOOL_SET_CONTRACT, STAFF_OUTCOME_CHANGED, kNotChanged));
    CHECK(test, broken_of(STAFF_TOOL_SET_CONTRACT, STAFF_OUTCOME_UNCHANGED, kNotChanged));
}

static void t_a_role_or_position_out_of_range_is_broken(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_SET_ROLE, STAFF_OUTCOME_CHANGED);
    CHECK(test, rb_scene());
    answered.position = 33;
    CHECK(test, broken_as(&answered, "", kNotChanged));
    answered.position = 0;
    CHECK(test, broken_as(&answered, "", kNotChanged));
    answered.position = RB_BARMAN;
    answered.role = 3;
    CHECK(test, broken_as(&answered, "", kNotChanged));
    answered.role = 255;
    CHECK(test, broken_as(&answered, "", kNotChanged));
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_SET_ROLE, STAFF_OUTCOME_BAD_ARGUMENTS);
    const rb_direct_run *run;
    core_str_t shown;
    bool is_error = false;
    CHECK(test, rb_scene());
    answered.text_bytes = 3;
    run = rb_direct(&answered, "abcd", 4, true);
    CHECK(test, rb_direct_text(run, &shown, &is_error) && is_error);
    CHECK(test, shown.len == strlen(kNotChanged) && memcmp(shown.ptr, kNotChanged, shown.len) == 0);
}

static void t_a_missing_scratch_is_broken(ctest_t *test) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    const rb_direct_run *run;
    core_str_t shown;
    bool is_error = false;
    CHECK(test, rb_scene());
    run = rb_direct(&answered, "", 0, false);
    CHECK(test, rb_direct_text(run, &shown, &is_error) && is_error);
    CHECK(test, shown.len == strlen(kUnavailable) && memcmp(shown.ptr, kUnavailable, shown.len) == 0);
}

static void t_stored_counts_past_the_arrays_are_read_within_them(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_SCHEDULE, "2026-12-01", 0);
    staff_answered_records listed = rb_answered(STAFF_TOOL_LIST_CONTRACTS, STAFF_OUTCOME_READ);
    staff_schedule_row row = rb_schedule_row("2026-12-04", 21, 360, RB_ALEX);
    CHECK(test, rb_scene() && rb_approval(rb_day("2026-12-01"), &row, 1));
    rb_book()->n_approvals = 4000000000u;
    rb_book()->n_rows = 4000000000u;
    rb_book()->n_staged = 4000000000u;
    rb_book()->approval[0].shifts = 4000000000u;
    CHECK(test, rb_publish());
    CHECK(test, rb_starts_with(&answered, "person;contract;date;start;end;position;worked;night;converted;approved_on\n"));
    CHECK(test, rb_starts_with(&listed, "Contracts: 0.\n"));
}

CTEST_SUITE("view_records_broken",
            {"a_tool_the_records_view_does_not_answer_is_broken", t_a_tool_the_records_view_does_not_answer_is_broken},
            {"an_outcome_a_read_tool_cannot_give_is_broken", t_an_outcome_a_read_tool_cannot_give_is_broken},
            {"an_outcome_a_write_tool_cannot_give_is_broken", t_an_outcome_a_write_tool_cannot_give_is_broken},
            {"an_outcome_past_the_last_is_broken", t_an_outcome_past_the_last_is_broken},
            {"bad_arguments_without_a_text_are_broken", t_bad_arguments_without_a_text_are_broken},
            {"an_export_of_no_part_or_no_month_is_broken", t_an_export_of_no_part_or_no_month_is_broken},
            {"an_approval_of_a_month_that_is_not_a_first_day_is_broken",
             t_an_approval_of_a_month_that_is_not_a_first_day_is_broken},
            {"a_contract_the_book_does_not_hold_is_broken", t_a_contract_the_book_does_not_hold_is_broken},
            {"a_role_or_position_out_of_range_is_broken", t_a_role_or_position_out_of_range_is_broken},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_missing_scratch_is_broken", t_a_missing_scratch_is_broken},
            {"stored_counts_past_the_arrays_are_read_within_them", t_stored_counts_past_the_arrays_are_read_within_them})
