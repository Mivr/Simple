#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

int32_t eufx_day(const char *text);
int32_t eufx_weekday_from_sunday(int32_t day);

enum { MONDAY = 0, TUESDAY = 1, WEDNESDAY = 2, THURSDAY = 3, FRIDAY = 4, SATURDAY = 5, SUNDAY = 6 };

static const int32_t first_day_of_2000 = 10957;
static const int32_t last_day_of_2099 = 47481;

static void t_weekday_of_known_dates(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_weekday(first_day_of_2000), SATURDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2000-01-03")), MONDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2000-02-29")), TUESDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2001-09-11")), TUESDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2024-02-29")), THURSDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2024-03-01")), FRIDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2024-03-31")), SUNDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2025-01-01")), WEDNESDAY);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2026-12-01")), TUESDAY);
    CHECK_EQ_I64(t, eutime_weekday(last_day_of_2099), THURSDAY);
}

static int64_t weekday_step_errors(void) {
    int64_t wrong = 0;
    int32_t day;
    for (day = first_day_of_2000; day <= last_day_of_2099; day++) {
        int32_t weekday = eutime_weekday(day);
        wrong += weekday < MONDAY || weekday > SUNDAY;
        wrong += weekday != (eufx_weekday_from_sunday(day) + 6) % 7;
        if (day < last_day_of_2099) {
            wrong += eutime_weekday(day + 1) != (weekday + 1) % 7;
        }
    }
    return wrong;
}

static void t_weekday_steps_by_one_every_day_from_2000_to_2099(ctest_t *t) {
    CHECK_EQ_I64(t, weekday_step_errors(), 0);
}

static void t_week_monday_crosses_month_ends(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2024-03-01")), eufx_day("2024-02-26"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2024-03-03")), eufx_day("2024-02-26"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2024-03-04")), eufx_day("2024-03-04"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2026-12-01")), eufx_day("2026-11-30"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2024-02-29")), eufx_day("2024-02-26"));
}

static void t_week_monday_crosses_year_ends(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2025-01-01")), eufx_day("2024-12-30"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2021-01-03")), eufx_day("2020-12-28"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2027-01-01")), eufx_day("2026-12-28"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2024-12-31")), eufx_day("2024-12-30"));
}

static void t_week_monday_of_a_sunday_is_six_days_before(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2024-03-31")), eufx_day("2024-03-25"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2021-01-03")), eufx_day("2021-01-03") - 6);
}

static void t_week_monday_at_the_range_ends(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_week_monday(first_day_of_2000), eufx_day("1999-12-27"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2000-01-02")), eufx_day("1999-12-27"));
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("2000-01-03")), eufx_day("2000-01-03"));
    CHECK_EQ_I64(t, eutime_week_monday(last_day_of_2099), eufx_day("2099-12-28"));
}

static int64_t week_monday_errors(void) {
    int64_t wrong = 0;
    int32_t day;
    for (day = eufx_day("2000-01-03"); day <= last_day_of_2099; day++) {
        int32_t monday = eutime_week_monday(day);
        wrong += eutime_weekday(monday) != MONDAY;
        wrong += day - monday != eutime_weekday(day);
        wrong += day - monday < 0 || day - monday > 6;
    }
    return wrong;
}

static void t_week_monday_of_every_day_is_a_monday_at_most_six_days_before(ctest_t *t) {
    CHECK_EQ_I64(t, week_monday_errors(), 0);
}

static const int32_t outside_2000_to_2099[] = {
    10956, 47482, 0, -1, 84005, 84006, INT32_MIN, INT32_MAX, INT32_MIN + 1, INT32_MAX - 1,
};

static void t_days_outside_2000_to_2099_give_0(ctest_t *t) {
    size_t index;
    for (index = 0; index < sizeof outside_2000_to_2099 / sizeof outside_2000_to_2099[0]; index++) {
        CHECK_EQ_I64(t, eutime_weekday(outside_2000_to_2099[index]), 0);
        CHECK_EQ_I64(t, eutime_week_monday(outside_2000_to_2099[index]), 0);
    }
    CHECK_EQ_I64(t, eutime_week_monday(eufx_day("1999-12-31")), 0);
    CHECK_EQ_I64(t, eutime_weekday(eufx_day("2100-01-01")), 0);
}

CTEST_SUITE("eutime_week",
    {"weekday_of_known_dates", t_weekday_of_known_dates},
    {"weekday_steps_by_one_every_day_from_2000_to_2099", t_weekday_steps_by_one_every_day_from_2000_to_2099},
    {"week_monday_crosses_month_ends", t_week_monday_crosses_month_ends},
    {"week_monday_crosses_year_ends", t_week_monday_crosses_year_ends},
    {"week_monday_of_a_sunday_is_six_days_before", t_week_monday_of_a_sunday_is_six_days_before},
    {"week_monday_at_the_range_ends", t_week_monday_at_the_range_ends},
    {"week_monday_of_every_day_is_a_monday_at_most_six_days_before",
        t_week_monday_of_every_day_is_a_monday_at_most_six_days_before},
    {"days_outside_2000_to_2099_give_0", t_days_outside_2000_to_2099_give_0})
