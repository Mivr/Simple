#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

int32_t eufx_day(const char *text);

static const int32_t first_day_of_2000 = 10957;
static const int32_t last_day_of_2099 = 47481;
static const int32_t first_day_of_2100 = 47482;

static void t_month_first_is_the_first_of_the_same_month(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2024-02-29")), eufx_day("2024-02-01"));
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2024-02-01")), eufx_day("2024-02-01"));
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2024-03-01")), eufx_day("2024-03-01"));
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2023-12-31")), eufx_day("2023-12-01"));
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2024-01-01")), eufx_day("2024-01-01"));
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2000-02-29")), eufx_day("2000-02-01"));
    CHECK_EQ_I64(t, eutime_month_first(first_day_of_2000), first_day_of_2000);
    CHECK_EQ_I64(t, eutime_month_first(last_day_of_2099), eufx_day("2099-12-01"));
    CHECK_EQ_I64(t, eutime_month_first(19782), 19754);
}

static int64_t month_first_text_errors(void) {
    int64_t wrong = 0;
    int32_t day;
    for (day = first_day_of_2000; day <= last_day_of_2099; day++) {
        char text[10];
        char first_text[10];
        wrong += eutime_day_to_text(day, text, sizeof text) != 10;
        wrong += eutime_day_to_text(eutime_month_first(day), first_text, sizeof first_text) != 10;
        wrong += memcmp(text, first_text, 8) != 0;
        wrong += memcmp(first_text + 8, "01", 2) != 0;
    }
    return wrong;
}

static void t_month_first_of_every_day_keeps_its_year_and_month(ctest_t *t) {
    CHECK_EQ_I64(t, month_first_text_errors(), 0);
}

static void t_month_next_crosses_month_and_year_ends(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2024-01-01")), eufx_day("2024-02-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2024-02-01")), eufx_day("2024-03-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2023-02-01")), eufx_day("2023-03-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2023-12-01")), eufx_day("2024-01-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2024-04-01")), eufx_day("2024-05-01"));
    CHECK_EQ_I64(t, eutime_month_next(first_day_of_2000), eufx_day("2000-02-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2000-02-01")), eufx_day("2000-03-01"));
}

static void t_month_next_of_december_2099_is_the_first_day_of_2100(ctest_t *t) {
    CHECK_EQ_I64(t, first_day_of_2100, eufx_day("2100-01-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2099-12-01")), first_day_of_2100);
    CHECK_EQ_I64(t, eutime_month_next(last_day_of_2099), first_day_of_2100);
}

static void t_month_next_of_a_day_inside_a_month_is_the_next_first(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2024-02-29")), eufx_day("2024-03-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2024-01-31")), eufx_day("2024-02-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2023-12-31")), eufx_day("2024-01-01"));
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2024-06-15")), eufx_day("2024-07-01"));
}

static void t_month_days_follow_the_gregorian_leap_rule(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2024-02-01")), 29);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2023-02-01")), 28);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2000-02-01")), 29);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2096-02-01")), 29);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2099-02-01")), 28);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2001-02-01")), 28);
}

static void t_month_days_of_every_month_of_2024(ctest_t *t) {
    static const int32_t expected[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int32_t month = eufx_day("2024-01-01");
    int32_t index;
    for (index = 0; index < 12; index++) {
        CHECK_EQ_I64(t, eutime_month_days(month), expected[index]);
        month = eutime_month_next(month);
    }
    CHECK_EQ_I64(t, month, eufx_day("2025-01-01"));
}

static void t_month_days_of_a_day_inside_a_month_is_the_length_of_that_month(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2024-02-29")), 29);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2023-02-15")), 28);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2024-04-30")), 30);
    CHECK_EQ_I64(t, eutime_month_days(last_day_of_2099), 31);
}

typedef struct month_walk_t {
    int32_t months;
    int32_t days;
    int32_t leap_februaries;
    int64_t wrong;
    int32_t end;
} month_walk_t;

static month_walk_t walk_months(void) {
    month_walk_t walk = {0, 0, 0, 0, first_day_of_2000};
    while (walk.end <= last_day_of_2099 && walk.months < 2000) {
        int32_t length = eutime_month_days(walk.end);
        int32_t next = eutime_month_next(walk.end);
        walk.wrong += eutime_month_first(walk.end) != walk.end;
        walk.wrong += next - walk.end != length;
        walk.wrong += length < 28 || length > 31;
        walk.leap_februaries += length == 29;
        walk.days += length;
        walk.months++;
        walk.end = next;
    }
    return walk;
}

static void t_walking_months_covers_2000_to_2099_exactly(ctest_t *t) {
    month_walk_t walk = walk_months();
    CHECK_EQ_I64(t, walk.wrong, 0);
    CHECK_EQ_I64(t, walk.months, 1200);
    CHECK_EQ_I64(t, walk.days, 36525);
    CHECK_EQ_I64(t, walk.leap_februaries, 25);
    CHECK_EQ_I64(t, walk.end, first_day_of_2100);
}

static void t_2100_is_outside_the_month_range_and_gives_0(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("2100-02-28")), 0);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("2100-02-01")), 0);
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("2100-02-01")), 0);
    CHECK_EQ_I64(t, eutime_month_next(first_day_of_2100), 0);
}

static const int32_t outside_2000_to_2099[] = {
    10956, 47482, 0, -1, 84005, 84006, INT32_MIN, INT32_MAX, INT32_MIN + 1, INT32_MAX - 1,
};

static void t_days_outside_2000_to_2099_give_0(ctest_t *t) {
    size_t index;
    for (index = 0; index < sizeof outside_2000_to_2099 / sizeof outside_2000_to_2099[0]; index++) {
        int32_t day = outside_2000_to_2099[index];
        CHECK_EQ_I64(t, eutime_month_first(day), 0);
        CHECK_EQ_I64(t, eutime_month_next(day), 0);
        CHECK_EQ_I64(t, eutime_month_days(day), 0);
    }
    CHECK_EQ_I64(t, eutime_month_first(eufx_day("1999-12-31")), 0);
    CHECK_EQ_I64(t, eutime_month_next(eufx_day("1999-12-01")), 0);
    CHECK_EQ_I64(t, eutime_month_days(eufx_day("1999-12-01")), 0);
}

CTEST_SUITE("eutime_month",
    {"month_first_is_the_first_of_the_same_month", t_month_first_is_the_first_of_the_same_month},
    {"month_first_of_every_day_keeps_its_year_and_month", t_month_first_of_every_day_keeps_its_year_and_month},
    {"month_next_crosses_month_and_year_ends", t_month_next_crosses_month_and_year_ends},
    {"month_next_of_december_2099_is_the_first_day_of_2100", t_month_next_of_december_2099_is_the_first_day_of_2100},
    {"month_next_of_a_day_inside_a_month_is_the_next_first", t_month_next_of_a_day_inside_a_month_is_the_next_first},
    {"month_days_follow_the_gregorian_leap_rule", t_month_days_follow_the_gregorian_leap_rule},
    {"month_days_of_every_month_of_2024", t_month_days_of_every_month_of_2024},
    {"month_days_of_a_day_inside_a_month_is_the_length_of_that_month",
        t_month_days_of_a_day_inside_a_month_is_the_length_of_that_month},
    {"walking_months_covers_2000_to_2099_exactly", t_walking_months_covers_2000_to_2099_exactly},
    {"2100_is_outside_the_month_range_and_gives_0", t_2100_is_outside_the_month_range_and_gives_0},
    {"days_outside_2000_to_2099_give_0", t_days_outside_2000_to_2099_give_0})
