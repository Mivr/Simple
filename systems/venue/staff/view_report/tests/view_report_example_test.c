#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { ANA = 3, BAR_A = 12, BAR_B = 13, DOOR_C = 14, LAST_PERSON = 16 };

static const char k_report[] =
    "Labour report 2026-11, Bar A (12): part_time 4:00 a day, summarised 1 month from 2026-11.\n"
    "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; unchanged since.\n"
    "Week 2026-11-02:\n"
    "  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before -\n"
    "  Sat 2026-11-07 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before 16:00 | planned, not "
    "confirmed\n"
    "  week: 15:00 worked, 17:08 converted; longest rest 118:00\n"
    "Period 2026-11-01 to 2026-11-30: norm 84:00 (21 working days x 4:00), converted 17:08, below the norm by 66:52 "
    "(idle time).\n"
    "Findings: TIMES_NOT_CONFIRMED Sat 2026-11-07 (rule 13), BELOW_NORM period 2026-11-01 to 2026-11-30 (rule 6).\n"
    "Not declared in 2026-11 (shifts by people without a labour contract): none.\n";

static const char k_coverage[] =
    "Night 2026-11-07 (Saturday): bar 1168.00 EUR in 135 receipts, door 768.00 EUR in 96 receipts. Fails: load at "
    "01:00 (bar).\n"
    "Bar: fails.\n"
    "Bar  | 23:00 39 rc 310.50 | 1 declared | ok\n"
    "Bar  | 00:00 44 rc 402.00 | 1 declared | ok\n"
    "Bar  | 01:00 52 rc 455.50 | 1 declared, 1 not declared | load: needs 2 declared\n"
    "Bar turnover per declared staff-hour: 155.73 EUR (7:30 declared hours): ok.\n"
    "Door: ok.\n"
    "Door | 23:00 60 rc 480.00 | 2 declared | ok\n"
    "Door | 00:00 36 rc 288.00 | 1 declared | ok\n";

static bool shift(unsigned event, const char *night, vr_when when, vr_who who) {
    vr_shift_spec spec = {event, night, when.hour, 0, when.minutes, who.position, who.person, true};
    return vr_shift(&spec);
}

static bool report_contracts(void) {
    staff_contract owner = vr_contract(ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    staff_contract added = vr_contract(BAR_A, STAFF_KIND_PART_TIME, "2026-10-15", 240);
    added.reference_months = 1;
    added.period_start_day = vr_day("2026-11-01");
    added.register_day = vr_day("2026-10-14");
    added.medical_day = vr_day("2026-10-10");
    added.flags = CONTRACTS_NIGHT_WORKER;
    return vr_put(&owner) && vr_put(&added) && vr_role(VR_BAR, STAFF_ROLE_BAR) && vr_role(VR_DOOR, STAFF_ROLE_DOOR);
}

static void t_report_example(ctest_t *test) {
    vr_shift_spec unconfirmed = {2, "2026-11-07", 22, 0, 480, VR_BAR, BAR_A, false};
    staff_answered_report answered = vr_report("2026-11", NULL, BAR_A);
    CHECK(test, vr_scene(vr_local("2026-10-28", 18, 0)) && vr_people_up_to(LAST_PERSON) && vr_person(ANA, "Ana Petrova"));
    CHECK(test, vr_person(BAR_A, "Bar A") && report_contracts() && shift(1, "2026-11-06", (vr_when){22, 480}, (vr_who){VR_BAR, BAR_A}));
    CHECK(test, vr_shift(&unconfirmed) && vr_approve(vr_month("2026-11"), ANA, 0));
    vr_set_now(vr_local("2026-12-02", 11, 0));
    CHECK_EQ_STR(test, vr_text(&answered), k_report);
}

static bool coverage_contracts(void) {
    staff_contract bar = vr_contract(BAR_B, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    staff_contract door = vr_contract(DOOR_C, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    staff_contract second = vr_contract(DOOR_C + 1u, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    return vr_put(&bar) && vr_put(&door) && vr_put(&second) && vr_role(VR_BAR, STAFF_ROLE_BAR) &&
           vr_role(VR_DOOR, STAFF_ROLE_DOOR);
}

static bool coverage_shifts(void) {
    return shift(1, "2026-11-07", (vr_when){22, 480}, (vr_who){VR_BAR, BAR_B}) && shift(2, "2026-11-08", (vr_when){1, 60}, (vr_who){VR_BAR, LAST_PERSON}) &&
           shift(3, "2026-11-07", (vr_when){22, 480}, (vr_who){VR_DOOR, DOOR_C}) && shift(4, "2026-11-07", (vr_when){22, 120}, (vr_who){VR_DOOR, DOOR_C + 1u});
}

static bool coverage_figures(void) {
    int32_t night = vr_day("2026-11-07");
    return vr_figures(night, (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_2300}, 39, 31050) &&
           vr_figures(night, (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_0000}, 44, 40200) &&
           vr_figures(night, (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_0100}, 52, 45550) &&
           vr_figures(night, (vr_cell){VENUE_MONEY_LANE_DOOR, VR_HOUR_2300}, 60, 48000) &&
           vr_figures(night, (vr_cell){VENUE_MONEY_LANE_DOOR, VR_HOUR_0000}, 36, 28800);
}

static void t_coverage_example(ctest_t *test) {
    staff_answered_report answered = vr_coverage_night("2026-11-07");
    CHECK(test, vr_scene(vr_local("2026-11-09", 12, 0)) && vr_people_up_to(LAST_PERSON));
    CHECK(test, coverage_contracts() && coverage_shifts() && coverage_figures());
    CHECK_EQ_STR(test, vr_text(&answered), k_coverage);
}

CTEST_SUITE("view_report_example", {"report_example", t_report_example}, {"coverage_example", t_coverage_example})
