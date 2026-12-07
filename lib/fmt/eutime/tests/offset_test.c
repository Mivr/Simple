#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

int32_t eufx_day(const char *text);
void eufx_date_text(char *out, int32_t year, int32_t month, int32_t day);
int64_t eufx_at(int32_t day, int64_t second_of_day);
int32_t eufx_weekday_from_sunday(int32_t day);

typedef struct season_t {
    const char *march_sunday;
    int64_t summer_from;
    const char *october_sunday;
    int64_t summer_until;
} season_t;

static const season_t seasons[] = {
    {"1970-03-29", 7520400, "1970-10-25", 25664400},
    {"2000-03-26", 954032400, "2000-10-29", 972781200},
    {"2018-03-25", 1521939600, "2018-10-28", 1540688400},
    {"2024-03-31", 1711846800, "2024-10-27", 1729990800},
    {"2026-03-29", 1774746000, "2026-10-25", 1792890000},
    {"2029-03-25", 1869094800, "2029-10-28", 1887843600},
    {"2100-03-28", 4109878800, "2100-10-31", 4128627600},
    {"2199-03-31", 7234275600, "2199-10-27", 7252419600},
};

static const int32_t bases[] = {7200, 0, 3600};

static void check_season(ctest_t *t, const season_t *s, int32_t base) {
    CHECK_EQ_I64(t, eutime_offset_s(s->summer_from - 1, base), base);
    CHECK_EQ_I64(t, eutime_offset_s(s->summer_from, base), base + 3600);
    CHECK_EQ_I64(t, eutime_offset_s(s->summer_until - 1, base), base + 3600);
    CHECK_EQ_I64(t, eutime_offset_s(s->summer_until, base), base);
}

static void t_summer_runs_from_and_until_one_utc_on_the_listed_sundays(ctest_t *t) {
    size_t i, b;
    for (i = 0; i < sizeof seasons / sizeof seasons[0]; i++) {
        for (b = 0; b < sizeof bases / sizeof bases[0]; b++) {
            check_season(t, &seasons[i], bases[b]);
        }
    }
}

static void t_listed_instants_are_one_utc_on_a_sunday(ctest_t *t) {
    size_t i;
    for (i = 0; i < sizeof seasons / sizeof seasons[0]; i++) {
        int32_t march = eufx_day(seasons[i].march_sunday);
        int32_t october = eufx_day(seasons[i].october_sunday);
        CHECK_EQ_I64(t, eufx_at(march, 3600), seasons[i].summer_from);
        CHECK_EQ_I64(t, eufx_at(october, 3600), seasons[i].summer_until);
        CHECK_EQ_I64(t, eufx_weekday_from_sunday(march), 0);
        CHECK_EQ_I64(t, eufx_weekday_from_sunday(october), 0);
    }
}

static int64_t window_changes(int32_t year, int32_t month, int32_t base, int64_t *wrong) {
    char text[11];
    int64_t sundays = 0;
    int32_t d;
    for (d = 25; d <= 31; d++) {
        int64_t at;
        int32_t day;
        eufx_date_text(text, year, month, d);
        day = eufx_day(text);
        at = eufx_at(day, 3600);
        if (eufx_weekday_from_sunday(day) == 0) {
            sundays++;
            *wrong += eutime_offset_s(at, base) - eutime_offset_s(at - 1, base) != (month == 3 ? 3600 : -3600);
        } else {
            *wrong += eutime_offset_s(at, base) != eutime_offset_s(at - 1, base);
        }
    }
    return sundays;
}

static void t_every_year_switches_on_the_last_sunday_only(ctest_t *t) {
    int64_t wrong = 0;
    int64_t sundays = 0;
    int32_t year;
    for (year = 1970; year <= 2199; year++) {
        sundays += window_changes(year, 3, 7200, &wrong);
        sundays += window_changes(year, 10, 0, &wrong);
    }
    CHECK_EQ_I64(t, sundays, 2 * 230);
    CHECK_EQ_I64(t, wrong, 0);
}

static int64_t season_errors(int32_t year, int32_t base) {
    char text[11];
    int64_t wrong = 0;
    eufx_date_text(text, year, 1, 1);
    wrong += eutime_offset_s(eufx_at(eufx_day(text), 0), base) != base;
    eufx_date_text(text, year, 3, 24);
    wrong += eutime_offset_s(eufx_at(eufx_day(text), 86399), base) != base;
    eufx_date_text(text, year, 4, 1);
    wrong += eutime_offset_s(eufx_at(eufx_day(text), 0), base) != base + 3600;
    eufx_date_text(text, year, 10, 24);
    wrong += eutime_offset_s(eufx_at(eufx_day(text), 86399), base) != base + 3600;
    eufx_date_text(text, year, 11, 1);
    wrong += eutime_offset_s(eufx_at(eufx_day(text), 0), base) != base;
    eufx_date_text(text, year, 12, 31);
    wrong += eutime_offset_s(eufx_at(eufx_day(text), 86399), base) != base;
    return wrong;
}

static void t_april_to_late_october_is_summer_and_the_rest_standard(ctest_t *t) {
    int64_t wrong = 0;
    int32_t year;
    for (year = 1970; year <= 2199; year++) {
        wrong += season_errors(year, 7200) + season_errors(year, 0);
    }
    CHECK_EQ_I64(t, wrong, 0);
}

static void t_offset_is_base_or_base_plus_one_hour_for_any_base(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_offset_s(1700000000, -18000), -18000);
    CHECK_EQ_I64(t, eutime_offset_s(1720000000, -18000), -14400);
    CHECK_EQ_I64(t, eutime_offset_s(1720000000, 64800), 68400);
}

static void t_negative_utc_counts_as_the_epoch(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_offset_s(-1, 7200), 7200);
    CHECK_EQ_I64(t, eutime_offset_s(-15000000, 7200), 7200);
    CHECK_EQ_I64(t, eutime_offset_s(INT64_MIN, 0), 0);
}

static void t_utc_after_2199_counts_as_its_last_second(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_offset_s(7258118399, 7200), 7200);
    CHECK_EQ_I64(t, eutime_offset_s(7258118400 + 15000000, 7200), 7200);
    CHECK_EQ_I64(t, eutime_offset_s(INT64_MAX, 7200), 7200);
}

static void t_base_is_clamped_to_eighteen_hours(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_offset_s(1700000000, INT32_MAX), 64800);
    CHECK_EQ_I64(t, eutime_offset_s(1720000000, INT32_MAX), 68400);
    CHECK_EQ_I64(t, eutime_offset_s(1700000000, INT32_MIN), -64800);
    CHECK_EQ_I64(t, eutime_offset_s(1720000000, -64801), -61200);
    CHECK_EQ_I64(t, eutime_offset_s(1700000000, 64801), 64800);
}

CTEST_SUITE("eutime_offset",
    {"summer_runs_from_and_until_one_utc_on_the_listed_sundays",
        t_summer_runs_from_and_until_one_utc_on_the_listed_sundays},
    {"listed_instants_are_one_utc_on_a_sunday", t_listed_instants_are_one_utc_on_a_sunday},
    {"every_year_switches_on_the_last_sunday_only", t_every_year_switches_on_the_last_sunday_only},
    {"april_to_late_october_is_summer_and_the_rest_standard",
        t_april_to_late_october_is_summer_and_the_rest_standard},
    {"offset_is_base_or_base_plus_one_hour_for_any_base", t_offset_is_base_or_base_plus_one_hour_for_any_base},
    {"negative_utc_counts_as_the_epoch", t_negative_utc_counts_as_the_epoch},
    {"utc_after_2199_counts_as_its_last_second", t_utc_after_2199_counts_as_its_last_second},
    {"base_is_clamped_to_eighteen_hours", t_base_is_clamped_to_eighteen_hours})
