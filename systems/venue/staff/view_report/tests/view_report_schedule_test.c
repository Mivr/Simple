#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { ANA = 1, BAR_A = 2, CAI = 3 };

static bool shift(unsigned event, const char *night, uint32_t person, bool fixed) {
    vr_shift_spec spec = {event, night, 22, 0, 480, VR_BAR, person, fixed};
    return vr_shift(&spec);
}

static bool world(void) {
    staff_contract contract = vr_contract(BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    contract.reference_months = 1;
    contract.period_start_day = vr_day("2026-11-01");
    return vr_scene(vr_local("2026-10-28", 18, 0)) && vr_person(ANA, "Ana Petrova") && vr_person(BAR_A, "Bar A") &&
           vr_person(CAI, "Cai Sample") && vr_put(&contract) && shift(1, "2026-11-06", BAR_A, true) &&
           shift(2, "2026-11-13", BAR_A, false) && shift(3, "2026-11-07", CAI, true);
}

static const char *line_of(const char *text, size_t row) {
    return vr_row(text, row);
}

static void t_an_approved_month_is_shown_unchanged_since(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, world() && vr_approve(vr_month("2026-11"), ANA, 0));
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 1), "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; unchanged since.");
}

static void t_an_approval_after_the_month_started_says_so(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, world());
    vr_set_now(vr_local("2026-11-03", 9, 0));
    CHECK(test, vr_approve(vr_month("2026-11"), ANA, 1));
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 1),
                 "Schedule 2026-11: approved 2026-11-03 by Ana Petrova (after the month started); unchanged since.");
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 9), "Findings: APPROVED_LATE 2026-11 (rule 14).");
}

static void t_a_shift_added_after_the_approval_is_a_change(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, world() && vr_approve(vr_month("2026-11"), ANA, 0));
    CHECK(test, shift(4, "2026-11-20", BAR_A, true));
    vr_set_now(vr_local("2026-12-02", 10, 0));
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 1), "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; changed since approval.");
}

static void t_an_approval_with_another_fingerprint_is_a_change(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, world() && vr_approve_stale(vr_month("2026-11"), ANA));
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 1), "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; changed since approval.");
}

static void t_an_approver_nobody_knows_is_named_by_number(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, world() && vr_approve(vr_month("2026-11"), 77, 0));
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 1), "Schedule 2026-11: approved 2026-10-28 by person 77; unchanged since.");
}

static void t_an_approval_without_a_day_prints_no_day(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, world() && vr_approve(vr_month("2026-11"), ANA, 0));
    memset(vr_book()->approved_on, 0, sizeof vr_book()->approved_on);
    CHECK_EQ_STR(test, line_of(vr_text(&answered), 1), "Schedule 2026-11: approved by Ana Petrova; unchanged since.");
}

CTEST_SUITE("view_report_schedule",
            {"an_approval_without_a_day_prints_no_day", t_an_approval_without_a_day_prints_no_day},
            {"an_approved_month_is_shown_unchanged_since", t_an_approved_month_is_shown_unchanged_since},
            {"an_approval_after_the_month_started_says_so", t_an_approval_after_the_month_started_says_so},
            {"a_shift_added_after_the_approval_is_a_change", t_a_shift_added_after_the_approval_is_a_change},
            {"an_approval_with_another_fingerprint_is_a_change", t_an_approval_with_another_fingerprint_is_a_change},
            {"an_approver_nobody_knows_is_named_by_number", t_an_approver_nobody_knows_is_named_by_number})
