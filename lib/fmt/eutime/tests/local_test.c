#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

int32_t eufx_day(const char *text);
int64_t eufx_at(int32_t day, int64_t second_of_day);

static const int64_t march_switch_2024 = 1711846800;
static const int64_t october_switch_2024 = 1729990800;
static const int32_t march_sunday_2024 = 19813;
static const int32_t october_sunday_2024 = 20023;

static void t_local_day_turns_at_local_midnight_in_winter_and_summer(ctest_t *t) {
    int64_t winter_midnight = eufx_at(eufx_day("2024-01-15"), -7200);
    int64_t summer_midnight = eufx_at(eufx_day("2024-07-01"), -10800);
    CHECK_EQ_I64(t, eutime_local_day(winter_midnight, 7200), eufx_day("2024-01-15"));
    CHECK_EQ_I64(t, eutime_local_day(winter_midnight - 1, 7200), eufx_day("2024-01-14"));
    CHECK_EQ_I64(t, eutime_local_day(summer_midnight, 7200), eufx_day("2024-07-01"));
    CHECK_EQ_I64(t, eutime_local_day(summer_midnight - 1, 7200), eufx_day("2024-06-30"));
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(19905, -3600), 0), 19905);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(19905, -3601), 0), 19904);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(19737, 0), 0), 19737);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(19737, -1), 0), 19736);
}

static void t_local_day_crosses_leap_days_of_2000_and_not_2100(ctest_t *t) {
    int32_t leap = eufx_day("2000-02-29");
    int32_t before_march_2100 = eufx_day("2100-02-28");
    CHECK_EQ_I64(t, leap, 11016);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(leap, -7200), 7200), leap);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(leap + 1, -7201), 7200), leap);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(leap + 1, -7200), 7200), eufx_day("2000-03-01"));
    CHECK_EQ_I64(t, before_march_2100, 47540);
    CHECK_EQ_I64(t, eutime_local_day(eufx_at(before_march_2100 + 1, 0), 0), eufx_day("2100-03-01"));
}

static void t_march_skipped_hour_maps_as_standard_time(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 10799, 7200), march_switch_2024 - 1);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 10800, 7200), march_switch_2024);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 12600, 7200), march_switch_2024 + 1800);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 14400, 7200), march_switch_2024);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 14401, 7200), march_switch_2024 + 1);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 3599, 0), march_switch_2024 - 1);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 3600, 0), march_switch_2024);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 7199, 0), march_switch_2024 + 3599);
    CHECK_EQ_I64(t, eutime_local_to_utc(march_sunday_2024, 7200, 0), march_switch_2024);
}

static void t_october_repeated_hour_maps_to_the_summer_occurrence(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 10799, 7200), october_switch_2024 - 3601);
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 10800, 7200), october_switch_2024 - 3600);
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 14399, 7200), october_switch_2024 - 1);
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 14400, 7200), october_switch_2024 + 3600);
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 3600, 0), october_switch_2024 - 3600);
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 7199, 0), october_switch_2024 - 1);
    CHECK_EQ_I64(t, eutime_local_to_utc(october_sunday_2024, 7200, 0), october_switch_2024 + 3600);
}

static void t_local_wall_time_in_plain_winter_and_summer(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_local_to_utc(eufx_day("2024-01-15"), 0, 7200), eufx_at(eufx_day("2024-01-15"), -7200));
    CHECK_EQ_I64(t, eutime_local_to_utc(19905, 0, 7200), eufx_at(19905, -10800));
    CHECK_EQ_I64(t, eutime_local_to_utc(19905, 0, 0), eufx_at(19905, -3600));
    CHECK_EQ_I64(t, eutime_local_to_utc(0, 0, 0), 0);
    CHECK_EQ_I64(t, eutime_local_to_utc(0, 0, 7200), -7200);
}

static void t_second_of_day_outside_a_day_simply_adds(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_local_to_utc(19812, 86400 + 3600, 7200), eutime_local_to_utc(19813, 3600, 7200));
    CHECK_EQ_I64(t, eutime_local_to_utc(19813, -3600, 7200), eutime_local_to_utc(19812, 82800, 7200));
    CHECK_EQ_I64(t, eutime_local_to_utc(19812, 86400 + 14400, 7200), march_switch_2024);
    CHECK_EQ_I64(t, eutime_local_to_utc(19905, 10 * 86400, 0), eutime_local_to_utc(19915, 0, 0));
}

static int64_t round_trip_errors(int64_t from, int64_t until, int32_t base, int64_t repeated_from) {
    int64_t wrong = 0;
    int64_t u;
    for (u = from; u < until; u += 599) {
        int32_t day = eutime_local_day(u, base);
        int64_t second = u + eutime_offset_s(u, base) - eufx_at(day, 0);
        int64_t expected = (u >= repeated_from && u < repeated_from + 3600) ? u - 3600 : u;
        wrong += second < 0 || second > 86399;
        wrong += eutime_local_to_utc(day, (int32_t)second, base) != expected;
    }
    return wrong;
}

static void t_wall_time_of_an_instant_maps_back_except_the_repeated_hour(ctest_t *t) {
    int64_t year_start = eufx_at(eufx_day("2024-01-01"), 0);
    int64_t year_end = eufx_at(eufx_day("2025-01-01"), 0);
    CHECK_EQ_I64(t, round_trip_errors(year_start, year_end, 7200, october_switch_2024), 0);
    CHECK_EQ_I64(t, round_trip_errors(year_start, year_end, 0, october_switch_2024), 0);
    CHECK_EQ_I64(t, round_trip_errors(october_switch_2024 - 7200, october_switch_2024 + 7200, 3600,
                                      october_switch_2024), 0);
}

static void t_utc_outside_the_years_is_clamped(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_local_day(-1, 7200), 0);
    CHECK_EQ_I64(t, eutime_local_day(INT64_MIN, 0), 0);
    CHECK_EQ_I64(t, eutime_local_day(INT64_MIN, -3600), -1);
    CHECK_EQ_I64(t, eutime_local_day(INT64_MAX, 0), 84005);
    CHECK_EQ_I64(t, eutime_local_day(INT64_MAX, 7200), 84006);
    CHECK_EQ_I64(t, eutime_local_day(7258118400, 0), 84005);
}

static void t_days_outside_the_years_are_clamped(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_local_to_utc(-1, 0, 0), 0);
    CHECK_EQ_I64(t, eutime_local_to_utc(INT32_MIN, 0, 7200), -7200);
    CHECK_EQ_I64(t, eutime_local_to_utc(INT32_MIN, INT32_MIN, 7200), (int64_t)INT32_MIN - 7200);
    CHECK_EQ_I64(t, eutime_local_to_utc(84006, 0, 0), eufx_at(84005, 0));
    CHECK_EQ_I64(t, eutime_local_to_utc(INT32_MAX, INT32_MAX, INT32_MAX),
                 eufx_at(84005, INT32_MAX) - 64800);
    CHECK_EQ_I64(t, eutime_local_to_utc(19905, 0, INT32_MIN), eufx_at(19905, 64800 - 3600));
}

CTEST_SUITE("eutime_local",
    {"local_day_turns_at_local_midnight_in_winter_and_summer",
        t_local_day_turns_at_local_midnight_in_winter_and_summer},
    {"local_day_crosses_leap_days_of_2000_and_not_2100", t_local_day_crosses_leap_days_of_2000_and_not_2100},
    {"march_skipped_hour_maps_as_standard_time", t_march_skipped_hour_maps_as_standard_time},
    {"october_repeated_hour_maps_to_the_summer_occurrence",
        t_october_repeated_hour_maps_to_the_summer_occurrence},
    {"local_wall_time_in_plain_winter_and_summer", t_local_wall_time_in_plain_winter_and_summer},
    {"second_of_day_outside_a_day_simply_adds", t_second_of_day_outside_a_day_simply_adds},
    {"wall_time_of_an_instant_maps_back_except_the_repeated_hour",
        t_wall_time_of_an_instant_maps_back_except_the_repeated_hour},
    {"utc_outside_the_years_is_clamped", t_utc_outside_the_years_is_clamped},
    {"days_outside_the_years_are_clamped", t_days_outside_the_years_are_clamped})
