#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

static const char k_broken[] = "the labour tools are not available.\n";

static bool world(void) {
    staff_contract contract = vr_contract(VR_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    return vr_scene(vr_local("2026-12-02", 10, 0)) && vr_person(VR_ANA, "Ana Petrova") && vr_person(VR_BAR_A, "Bar A") &&
           vr_put(&contract) && vr_publish();
}

static bool says_broken(const staff_answered_report *answered, const char *tail, uint32_t flags) {
    core_str_t text;
    bool is_error = false;
    const vr_direct_run *run = vr_direct(answered, tail, flags);
    return vr_direct_text(run, &text, &is_error) && is_error && strcmp(text.ptr, k_broken) == 0;
}

static void t_a_tool_that_is_not_a_report_tool_is_broken(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    answered.call.ticket.tool = STAFF_TOOL_LIST_CONTRACTS;
    CHECK(test, says_broken(&answered, "", 0));
    answered.call.ticket.tool = STAFF_TOOL_COUNT;
    CHECK(test, says_broken(&answered, "", 0));
}

static void t_an_outcome_a_labour_read_cannot_give_is_broken(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    answered.outcome = STAFF_OUTCOME_CHANGED;
    CHECK(test, says_broken(&answered, "", 0));
    answered.outcome = STAFF_OUTCOME_UNCHANGED;
    CHECK(test, says_broken(&answered, "", 0));
    answered.outcome = STAFF_OUTCOME_REFUSED;
    CHECK(test, says_broken(&answered, "", 0));
    answered.outcome = STAFF_OUTCOME_BAD_ARGUMENTS + 1u;
    CHECK(test, says_broken(&answered, "", 0));
    answered.outcome = 0;
    CHECK(test, says_broken(&answered, "", 0));
}

static void t_bad_arguments_without_an_error_text_are_broken(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    answered.outcome = STAFF_OUTCOME_BAD_ARGUMENTS;
    CHECK(test, says_broken(&answered, "", 0));
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    answered.text_bytes = 3;
    CHECK(test, says_broken(&answered, "", VR_DIRECT_RAW));
    answered.text_bytes = 0;
    CHECK(test, says_broken(&answered, "abc", VR_DIRECT_RAW));
}

static void t_a_missing_selector_or_scratch_is_broken(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    CHECK(test, says_broken(&answered, "", VR_DIRECT_NO_SCRATCH));
    CHECK(test, says_broken(&answered, "", VR_DIRECT_NO_PEOPLE));
    answered = vr_coverage_night("2026-11-07");
    CHECK(test, says_broken(&answered, "", VR_DIRECT_NO_SCRATCH));
}

static void t_a_report_range_that_is_not_whole_months_is_broken(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    answered.from_day += 1;
    CHECK(test, says_broken(&answered, "", 0));
    answered = vr_report("2026-11", NULL, 0);
    answered.to_day -= 1;
    CHECK(test, says_broken(&answered, "", 0));
    answered = vr_report("2026-11", NULL, 0);
    answered.to_day = 0;
    CHECK(test, says_broken(&answered, "", 0));
}

static void t_a_report_of_five_months_or_backwards_is_broken(ctest_t *test) {
    staff_answered_report five = vr_report("2026-01", "2026-05", 0);
    staff_answered_report four = vr_report("2026-01", "2026-04", 0);
    staff_answered_report backwards = vr_report("2026-05", "2026-04", 0);
    bool is_error = false;
    CHECK(test, world());
    CHECK(test, says_broken(&five, "", 0));
    CHECK(test, says_broken(&backwards, "", 0));
    CHECK(test, strncmp(vr_say(&four, &is_error), "Labour report 2026-01 to 2026-04: ", 34) == 0 && !is_error);
}

static void t_a_report_outside_the_day_range_is_broken(ctest_t *test) {
    staff_answered_report early = vr_report("1999-12", NULL, 0);
    staff_answered_report late = vr_report("2100-01", NULL, 0);
    staff_answered_report edge = vr_report("2099-12", NULL, 0);
    bool is_error = false;
    CHECK(test, world());
    CHECK(test, says_broken(&early, "", 0));
    CHECK(test, says_broken(&late, "", 0));
    CHECK(test, strncmp(vr_say(&edge, &is_error), "Labour report 2099-12: ", 23) == 0 && !is_error);
}

static void t_a_coverage_range_that_does_not_hold_is_broken(ctest_t *test) {
    staff_answered_report backwards = vr_coverage_range("2026-11-08", "2026-11-07");
    staff_answered_report long_range = vr_coverage_range("2026-11-01", "2026-12-02");
    staff_answered_report outside = vr_coverage_night("1999-12-31");
    staff_answered_report only_to = vr_coverage_default();
    CHECK(test, world());
    only_to.to_day = vr_day("2026-11-07");
    CHECK(test, says_broken(&backwards, "", 0));
    CHECK(test, says_broken(&long_range, "", 0));
    CHECK(test, says_broken(&outside, "", 0));
    CHECK(test, says_broken(&only_to, "", 0));
}

static void t_thirty_one_nights_hold_and_thirty_two_do_not(ctest_t *test) {
    staff_answered_report thirty_one = vr_coverage_range("2026-11-01", "2026-12-01");
    staff_answered_report thirty_two = vr_coverage_range("2026-11-01", "2026-12-02");
    bool is_error = false;
    CHECK(test, world());
    CHECK(test, strncmp(vr_say(&thirty_one, &is_error), "Coverage 2026-11-01 to 2026-12-01: ", 35) == 0 && !is_error);
    CHECK(test, says_broken(&thirty_two, "", 0));
}

static void t_the_view_still_answers_once_whatever_the_answer_holds(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    const vr_direct_run *run;
    CHECK(test, world());
    answered.outcome = 200;
    answered.call.ticket.tool = 9999;
    run = vr_direct(&answered, "", 0);
    CHECK_EQ_U64(test, run->reserves, 1);
    CHECK_EQ_U64(test, run->commits, 1);
    CHECK_EQ_U64(test, run->reserved_kind, STAFF_CALL_REPLY);
}

CTEST_SUITE("view_report_broken",
            {"a_tool_that_is_not_a_report_tool_is_broken", t_a_tool_that_is_not_a_report_tool_is_broken},
            {"an_outcome_a_labour_read_cannot_give_is_broken", t_an_outcome_a_labour_read_cannot_give_is_broken},
            {"bad_arguments_without_an_error_text_are_broken", t_bad_arguments_without_an_error_text_are_broken},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_missing_selector_or_scratch_is_broken", t_a_missing_selector_or_scratch_is_broken},
            {"a_report_range_that_is_not_whole_months_is_broken", t_a_report_range_that_is_not_whole_months_is_broken},
            {"a_report_of_five_months_or_backwards_is_broken", t_a_report_of_five_months_or_backwards_is_broken},
            {"a_report_outside_the_day_range_is_broken", t_a_report_outside_the_day_range_is_broken},
            {"a_coverage_range_that_does_not_hold_is_broken", t_a_coverage_range_that_does_not_hold_is_broken},
            {"thirty_one_nights_hold_and_thirty_two_do_not", t_thirty_one_nights_hold_and_thirty_two_do_not},
            {"the_view_still_answers_once_whatever_the_answer_holds", t_the_view_still_answers_once_whatever_the_answer_holds})
