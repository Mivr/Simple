#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { BEN = 1, CAI = 2 };

static bool shift(unsigned event, const char *night, vr_when when, vr_who who) {
    vr_shift_spec spec = {event, night, when.hour, 0, when.minutes, who.position, who.person, true};
    return vr_shift(&spec);
}

static bool world(void) {
    staff_contract ben = vr_contract(BEN, STAFF_KIND_PART_TIME, "2026-09-01", 240);
    return vr_scene(vr_local("2026-11-12", 10, 0)) && vr_person(BEN, "Ben Sample") && vr_person(CAI, "Cai Sample") &&
           vr_put(&ben) && vr_role(VR_BAR, STAFF_ROLE_BAR) && vr_role(VR_DOOR, STAFF_ROLE_DOOR);
}

static bool staffed_night(const char *night, unsigned event) {
    int32_t day = vr_day(night);
    return shift(event, night, (vr_when){22, 480}, (vr_who){VR_BAR, BEN}) && vr_figures(day, (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_2300}, 10, 10000) &&
           vr_figures(day, (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_0000}, 1, 550);
}

static void t_an_unmirrored_device_makes_the_register_incomplete(ctest_t *test) {
    staff_answered_report answered = vr_coverage_night("2026-11-07");
    CHECK(test, world() && staffed_night("2026-11-07", 1));
    CHECK(test, vr_device(BOOKS_REGISTER_BAR, vr_day("2026-11-01"), "journal-1"));
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Night 2026-11-07 (Saturday): bar 105.50 EUR in 11 receipts, door 0.00 EUR in 0 receipts. "
                 "incomplete.\n"
                 "Bar: incomplete: sales on journal-1 are not visible here.\n"
                 "Bar  | 23:00 10 rc 100.00 | 1 declared | ok\n"
                 "Bar  | 00:00 1 rc 5.50 | 1 declared | ok\n"
                 "Bar turnover per declared staff-hour: 14.06 EUR (7:30 declared hours): ok.\n");
}

static void t_without_the_money_copy_no_night_counts(ctest_t *test) {
    staff_answered_report night = vr_coverage_night("2026-11-07");
    staff_answered_report range = vr_coverage_range("2026-11-07", "2026-11-07");
    core_str_t text;
    bool is_error = false;
    CHECK(test, world() && staffed_night("2026-11-07", 1) && vr_publish());
    CHECK(test, vr_direct_text(vr_direct(&night, "", VR_DIRECT_NO_MONEY), &text, &is_error));
    CHECK_EQ_STR(test, text.ptr, "Night 2026-11-07 (Saturday): no receipts.\n");
    CHECK(test, vr_direct_text(vr_direct(&range, "", VR_DIRECT_NO_MONEY), &text, &is_error));
    CHECK_EQ_STR(test, text.ptr, "Coverage 2026-11-07 to 2026-11-07: 0 nights with receipts, 0 fail, 0 incomplete.\n");
}

static void t_a_night_without_receipts_says_so(ctest_t *test) {
    staff_answered_report answered = vr_coverage_night("2026-11-10");
    CHECK(test, world());
    CHECK_EQ_STR(test, vr_text(&answered), "Night 2026-11-10 (Tuesday): no receipts.\n");
}

static void t_nobody_declared_fails_presence_and_turnover(ctest_t *test) {
    staff_answered_report answered = vr_coverage_night("2026-11-06");
    CHECK(test, world() && shift(1, "2026-11-06", (vr_when){22, 120}, (vr_who){VR_BAR, CAI}));
    CHECK(test, vr_figures(vr_day("2026-11-06"), (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_2300}, 3, 6000));
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Night 2026-11-06 (Friday): bar 60.00 EUR in 3 receipts, door 0.00 EUR in 0 receipts. Fails: "
                 "presence at 23:00 (bar), load at 23:00 (bar), turnover at 23:00 (bar).\n"
                 "Bar: fails.\n"
                 "Bar  | 23:00 3 rc 60.00 | 0 declared, 1 not declared | presence: nobody declared\n"
                 "Bar turnover per declared staff-hour: none (0:00 declared hours): above 300.00 EUR.\n");
}

static void t_a_range_lists_failing_nights_first(ctest_t *test) {
    staff_answered_report answered = vr_coverage_range("2026-11-04", "2026-11-08");
    CHECK(test, world() && staffed_night("2026-11-07", 1) && staffed_night("2026-11-05", 2));
    CHECK(test, vr_figures(vr_day("2026-11-06"), (vr_cell){VENUE_MONEY_LANE_DOOR, VR_HOUR_2300}, 1, 1000));
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Coverage 2026-11-04 to 2026-11-08: 3 nights with receipts, 1 fail, 0 incomplete.\n"
                 "2026-11-06 Fri | bar 0.00 EUR 0 rc | door 10.00 EUR 1 rc | fails: presence at 23:00 (door), load "
                 "at 23:00 (door)\n"
                 "2026-11-05 Thu | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n"
                 "2026-11-07 Sat | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n");
    answered.offset = 2;
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Coverage 2026-11-04 to 2026-11-08: 3 nights with receipts, 1 fail, 0 incomplete.\n"
                 "2026-11-07 Sat | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n");
}

static void t_the_default_range_is_the_last_seven_nights(ctest_t *test) {
    staff_answered_report answered = vr_coverage_default();
    CHECK(test, world() && staffed_night("2026-11-04", 1) && staffed_night("2026-11-11", 2));
    CHECK_EQ_STR(test, vr_text(&answered),
                 "Coverage 2026-11-04 to 2026-11-10: 1 night with receipts, 0 fail, 0 incomplete.\n"
                 "2026-11-04 Wed | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n");
}

static void t_a_clock_change_night_says_hours_are_counted_from_noon(ctest_t *test) {
    staff_answered_report answered = vr_coverage_night("2026-10-24");
    CHECK(test, world() && staffed_night("2026-10-24", 1));
    CHECK_EQ_STR(test, vr_row(vr_text(&answered), 5),
                 "Hours are counted from 12:00; on this night an hour label is one off against the shift times.");
}

static void t_high_turnover_per_staff_hour_fails(ctest_t *test) {
    staff_answered_report answered = vr_coverage_night("2026-11-07");
    CHECK(test, world() && shift(1, "2026-11-07", (vr_when){23, 60}, (vr_who){VR_BAR, BEN}));
    CHECK(test, vr_figures(vr_day("2026-11-07"), (vr_cell){VENUE_MONEY_LANE_BAR, VR_HOUR_2300}, 4, 40000));
    CHECK_EQ_STR(test, vr_row(vr_text(&answered), 0),
                 "Night 2026-11-07 (Saturday): bar 400.00 EUR in 4 receipts, door 0.00 EUR in 0 receipts. Fails: "
                 "turnover at 23:00 (bar).");
    CHECK_EQ_STR(test, vr_row(vr_text(&answered), 3),
                 "Bar turnover per declared staff-hour: 400.00 EUR (1:00 declared hours): above 300.00 EUR.");
}

CTEST_SUITE("view_report_coverage",
            {"an_unmirrored_device_makes_the_register_incomplete", t_an_unmirrored_device_makes_the_register_incomplete},
            {"without_the_money_copy_no_night_counts", t_without_the_money_copy_no_night_counts},
            {"a_night_without_receipts_says_so", t_a_night_without_receipts_says_so},
            {"nobody_declared_fails_presence_and_turnover", t_nobody_declared_fails_presence_and_turnover},
            {"a_range_lists_failing_nights_first", t_a_range_lists_failing_nights_first},
            {"the_default_range_is_the_last_seven_nights", t_the_default_range_is_the_last_seven_nights},
            {"a_clock_change_night_says_hours_are_counted_from_noon",
             t_a_clock_change_night_says_hours_are_counted_from_noon},
            {"high_turnover_per_staff_hour_fails", t_high_turnover_per_staff_hour_fails})
