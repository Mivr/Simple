#include "ctest/ctest.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum { BEN = 1, CAI = 2, H_2300 = 11, H_0000 = 12 };

static bool shift(unsigned event, const char *night, int hour, int minutes, uint8_t position, uint32_t person) {
    ltfx_shift_t record = {event, night, hour, 0, minutes, position, person, true};
    return ltfx_shift(&record);
}

static bool world(void) {
    contracts_contract_t ben = ltfx_contract(BEN, CONTRACTS_PART_TIME, "2026-09-01", 240);
    return ltfx_open(ltfx_local("2026-11-12", 10, 0)) && ltfx_person("Ben Sample", "ben@example.test") == BEN &&
           ltfx_person("Cai Sample", "cai@example.test") == CAI && ltfx_put(&ben) &&
           ltfx_rows(ltfx_ok("set_role", "{\"position\":\"Bar\",\"role\":\"bar\"}")) == 2 &&
           ltfx_rows(ltfx_ok("set_role", "{\"position\":\"Door\",\"role\":\"door\"}")) == 2;
}

static bool staffed_night(const char *night, unsigned event) {
    return shift(event, night, 22, 480, LTFX_BAR, BEN) &&
           ltfx_receipts(ltfx_day(night), SALES_REG_BAR, H_2300, 10, 1000) &&
           ltfx_receipts(ltfx_day(night), SALES_REG_BAR, H_0000, 1, 550);
}

static void t_an_unmirrored_device_makes_the_register_incomplete(ctest_t *test) {
    CHECK(test, world() && staffed_night("2026-11-07", 1));
    CHECK(test, ltfx_unmirrored_device(SALES_REG_BAR, ltfx_day("2026-11-01")));
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-07\"}"),
                 "Night 2026-11-07 (Saturday): bar 105.50 EUR in 11 receipts, door 0.00 EUR in 0 receipts. "
                 "incomplete.\n"
                 "Bar: incomplete: sales on journal-1 are not visible here.\n"
                 "Bar  | 23:00 10 rc 100.00 | 1 declared | ok\n"
                 "Bar  | 00:00 1 rc 5.50 | 1 declared | ok\n"
                 "Bar turnover per declared staff-hour: 14.06 EUR (7:30 declared hours): ok.\n");
}

static void t_without_the_fiscal_records_every_register_is_incomplete(ctest_t *test) {
    CHECK(test, world() && staffed_night("2026-11-07", 1));
    CHECK(test, ltfx_bind_without(FISCAL_SLICE));
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-07\"}"), 1),
                 "Bar: incomplete: sales on a fiscal device this system cannot see are not visible here.");
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{\"from_date\":\"2026-11-07\",\"to_date\":\"2026-11-07\"}"),
                 "Coverage 2026-11-07 to 2026-11-07: 1 night with receipts, 0 fail, 1 incomplete.\n"
                 "2026-11-07 Sat | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | incomplete (bar, door)\n");
}

static void t_a_night_without_receipts_says_so(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-10\"}"),
                 "Night 2026-11-10 (Tuesday): no receipts.\n");
}

static void t_nobody_declared_fails_presence_and_turnover(ctest_t *test) {
    CHECK(test, world() && shift(1, "2026-11-06", 22, 120, LTFX_BAR, CAI));
    CHECK(test, ltfx_receipts(ltfx_day("2026-11-06"), SALES_REG_BAR, H_2300, 3, 2000));
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-06\"}"),
                 "Night 2026-11-06 (Friday): bar 60.00 EUR in 3 receipts, door 0.00 EUR in 0 receipts. Fails: "
                 "presence at 23:00 (bar), load at 23:00 (bar), turnover at 23:00 (bar).\n"
                 "Bar: fails.\n"
                 "Bar  | 23:00 3 rc 60.00 | 0 declared, 1 not declared | presence: nobody declared\n"
                 "Bar turnover per declared staff-hour: none (0:00 declared hours): above 300.00 EUR.\n");
}

static void t_a_range_lists_failing_nights_first(ctest_t *test) {
    CHECK(test, world() && staffed_night("2026-11-07", 1) && staffed_night("2026-11-05", 2));
    CHECK(test, ltfx_receipts(ltfx_day("2026-11-06"), SALES_REG_DOOR, H_2300, 1, 1000));
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{\"from_date\":\"2026-11-04\",\"to_date\":\"2026-11-08\"}"),
                 "Coverage 2026-11-04 to 2026-11-08: 3 nights with receipts, 1 fail, 0 incomplete.\n"
                 "2026-11-06 Fri | bar 0.00 EUR 0 rc | door 10.00 EUR 1 rc | fails: presence at 23:00 (door), load "
                 "at 23:00 (door)\n"
                 "2026-11-05 Thu | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n"
                 "2026-11-07 Sat | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n");
    CHECK_EQ_STR(test,
                 ltfx_ok("get_staff_coverage", "{\"from_date\":\"2026-11-04\",\"to_date\":\"2026-11-08\",\"offset\":2}"),
                 "Coverage 2026-11-04 to 2026-11-08: 3 nights with receipts, 1 fail, 0 incomplete.\n"
                 "2026-11-07 Sat | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n");
}

static void t_the_default_range_is_the_last_seven_nights(ctest_t *test) {
    CHECK(test, world() && staffed_night("2026-11-04", 1) && staffed_night("2026-11-11", 2));
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{}"),
                 "Coverage 2026-11-04 to 2026-11-10: 1 night with receipts, 0 fail, 0 incomplete.\n"
                 "2026-11-04 Wed | bar 105.50 EUR 11 rc | door 0.00 EUR 0 rc | ok\n");
}

static void t_a_clock_change_night_says_hours_are_counted_from_noon(ctest_t *test) {
    CHECK(test, world() && staffed_night("2026-10-24", 1));
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_staff_coverage", "{\"date\":\"2026-10-24\"}"), 5),
                 "Hours are counted from 12:00; on this night an hour label is one off against the shift times.");
}

static void t_high_turnover_per_staff_hour_fails(ctest_t *test) {
    CHECK(test, world() && shift(1, "2026-11-07", 23, 60, LTFX_BAR, BEN));
    CHECK(test, ltfx_receipts(ltfx_day("2026-11-07"), SALES_REG_BAR, H_2300, 4, 10000));
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-07\"}"), 0),
                 "Night 2026-11-07 (Saturday): bar 400.00 EUR in 4 receipts, door 0.00 EUR in 0 receipts. Fails: "
                 "turnover at 23:00 (bar).");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-07\"}"), 3),
                 "Bar turnover per declared staff-hour: 400.00 EUR (1:00 declared hours): above 300.00 EUR.");
}

CTEST_SUITE("labourtool_coverage",
            {"an_unmirrored_device_makes_the_register_incomplete", t_an_unmirrored_device_makes_the_register_incomplete},
            {"without_the_fiscal_records_every_register_is_incomplete",
             t_without_the_fiscal_records_every_register_is_incomplete},
            {"a_night_without_receipts_says_so", t_a_night_without_receipts_says_so},
            {"nobody_declared_fails_presence_and_turnover", t_nobody_declared_fails_presence_and_turnover},
            {"a_range_lists_failing_nights_first", t_a_range_lists_failing_nights_first},
            {"the_default_range_is_the_last_seven_nights", t_the_default_range_is_the_last_seven_nights},
            {"a_clock_change_night_says_hours_are_counted_from_noon",
             t_a_clock_change_night_says_hours_are_counted_from_noon},
            {"high_turnover_per_staff_hour_fails", t_high_turnover_per_staff_hour_fails})
