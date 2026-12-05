#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

static bool shift(unsigned event, const char *night, vr_when when, uint32_t person) {
    vr_shift_spec spec = {event, night, when.hour, 0, when.minutes, VR_BAR, person, true};
    return vr_shift(&spec);
}

static bool world(void) {
    staff_contract contract = vr_contract(VR_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    return vr_scene(vr_local("2026-12-02", 10, 0)) && vr_person(VR_ANA, "Ana Petrova") && vr_person(VR_BAR_A, "Bar A") &&
           vr_person(VR_CAI, "Cai Sample") && vr_put(&contract) && shift(1, "2026-11-06", (vr_when){22, 480}, VR_BAR_A) &&
           shift(2, "2026-11-06", (vr_when){23, 240}, VR_CAI) && shift(3, "2026-11-13", (vr_when){20, 300}, VR_CAI);
}

static void t_the_whole_team_report_lists_people_without_a_contract_apart(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, 0);
    CHECK(test, world());
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Labour report 2026-11: 1 declared person.\n"
                 "Schedule 2026-11: not approved.\n"
                 "Bar A (2): part_time 4:00 a day, no summarised time.\n"
                 "Week 2026-11-02:\n"
                 "  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before -\n"
                 "  week: 7:30 worked, 8:34 converted; longest rest 118:00\n"
                 "Findings: SHIFT_TOO_LONG Fri 2026-11-06 (rule 1).\n"
                 "Not declared in 2026-11 (shifts by people without a labour contract):\n"
                 "  Cai Sample (3): 2 shifts, 9:00; first 2026-11-06\n");
}

static void t_a_person_without_a_contract_gets_their_findings_and_shifts(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-11", NULL, VR_CAI);
    CHECK(test, world());
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Labour report 2026-11, Cai Sample (3): not declared in 2026-11.\n"
                 "Schedule 2026-11: not approved.\n"
                 "Findings: NOT_APPROVED 2026-11 (rule 12), NOT_DECLARED Fri 2026-11-06 (rule 10), NOT_DECLARED Fri "
                 "2026-11-13 (rule 10).\n"
                 "Not declared in 2026-11 (shifts by people without a labour contract):\n"
                 "  Cai Sample (3): 2 shifts, 9:00; first 2026-11-06\n");
}

static void t_a_range_with_to_month_shows_each_month_and_the_rest_across_it(ctest_t *test) {
    staff_answered_report answered = vr_report("2026-10", "2026-11", VR_BAR_A);
    CHECK(test, world() && shift(4, "2026-10-30", (vr_when){22, 480}, VR_BAR_A));
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Labour report 2026-10 to 2026-11, Bar A (2): part_time 4:00 a day, no summarised time.\n"
                 "Schedule 2026-10: not approved.\n"
                 "Schedule 2026-11: not approved.\n"
                 "Week 2026-10-26:\n"
                 "  Fri 2026-10-30 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before -\n"
                 "  week: 7:30 worked, 8:34 converted; longest rest 118:00\n"
                 "Week 2026-11-02:\n"
                 "  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before 160:00\n"
                 "  week: 7:30 worked, 8:34 converted; longest rest 118:00\n"
                 "Findings: NOT_APPROVED 2026-10 (rule 12), SHIFT_TOO_LONG Fri 2026-10-30 (rule 1), NOT_APPROVED "
                 "2026-11 (rule 12), SHIFT_TOO_LONG Fri 2026-11-06 (rule 1).\n"
                 "Not declared in 2026-10 to 2026-11 (shifts by people without a labour contract): none.\n");
}

static void t_the_report_defaults_to_the_current_month(ctest_t *test) {
    staff_answered_report answered = vr_report(NULL, NULL, 0);
    CHECK(test, world());
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Labour report 2026-12: 1 declared person.\n"
                 "Schedule 2026-12: not approved.\n"
                 "Bar A (2): part_time 4:00 a day, no summarised time.\n"
                 "Findings: none.\n"
                 "Not declared in 2026-12 (shifts by people without a labour contract): none.\n");
}

static void t_times_count_as_unconfirmed_only_for_past_nights(ctest_t *test) {
    vr_shift_spec spec = {5, "2026-12-01", 22, 0, 240, VR_BAR, VR_BAR_A, false};
    staff_answered_report answered = vr_report(NULL, NULL, VR_BAR_A);
    CHECK(test, world() && vr_shift(&spec));
    vr_set_now(vr_local("2026-12-01", 20, 0));
    CHECK_EQ_STR(test, vr_row(vr_text(&answered), 3),
                 "  Tue 2026-12-01 22:00-02:00 | worked 4:00 | night 4:00 | converted 4:34 | rest before 592:00 | "
                 "planned, not confirmed");
    CHECK_EQ_STR(test, vr_row(vr_text(&answered), 5), "Findings: NOT_APPROVED 2026-12 (rule 12).");
    vr_set_now(vr_local("2026-12-02", 13, 0));
    CHECK_EQ_STR(test, vr_row(vr_text(&answered), 5),
                 "Findings: NOT_APPROVED 2026-12 (rule 12), TIMES_NOT_CONFIRMED Tue 2026-12-01 (rule 13).");
}

static void t_a_period_that_has_not_ended_says_so_and_has_no_norm_finding(ctest_t *test) {
    staff_contract contract = vr_contract(VR_CAI, STAFF_KIND_FULL_TIME, "2026-11-01", 480);
    staff_answered_report answered = vr_report("2026-12", NULL, VR_CAI);
    contract.reference_months = 2;
    contract.period_start_day = vr_day("2026-11-01");
    CHECK(test, world() && vr_put(&contract));
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Labour report 2026-12, Cai Sample (3): full_time 8:00 a day, summarised 2 months from 2026-11.\n"
                 "Schedule 2026-12: not approved.\n"
                 "Period 2026-11-01 to 2026-12-31: norm 328:00 (41 working days x 8:00), converted 9:34, below the "
                 "norm by 318:26 (idle time); the period has not ended.\n"
                 "Findings: none.\n"
                 "Not declared in 2026-12 (shifts by people without a labour contract): none.\n");
}

CTEST_SUITE("view_report_report",
            {"the_whole_team_report_lists_people_without_a_contract_apart",
             t_the_whole_team_report_lists_people_without_a_contract_apart},
            {"a_person_without_a_contract_gets_their_findings_and_shifts",
             t_a_person_without_a_contract_gets_their_findings_and_shifts},
            {"a_range_with_to_month_shows_each_month_and_the_rest_across_it",
             t_a_range_with_to_month_shows_each_month_and_the_rest_across_it},
            {"the_report_defaults_to_the_current_month", t_the_report_defaults_to_the_current_month},
            {"times_count_as_unconfirmed_only_for_past_nights", t_times_count_as_unconfirmed_only_for_past_nights},
            {"a_period_that_has_not_ended_says_so_and_has_no_norm_finding",
             t_a_period_that_has_not_ended_says_so_and_has_no_norm_finding})
