#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

enum {
    FIXED_HOLIDAYS = 10,
    SATURDAY = 5,
    GOOD_FRIDAY_BEFORE = 2,
    EASTER_MONDAY_AFTER = 1,
    JULIAN_TO_GREGORIAN_DAYS = 13,
    COMPUTUS_LUNAR_CYCLE = 19,
    COMPUTUS_LUNAR_STEP = 19,
    COMPUTUS_LUNAR_BASE = 15,
    COMPUTUS_MONTH_DAYS = 30,
    COMPUTUS_LEAP_CYCLE = 4,
    COMPUTUS_WEEK_CYCLE = 7,
    COMPUTUS_WEEK_BASE = 34,
    COMPUTUS_DAY_BASE = 114,
    COMPUTUS_MONTH_LENGTH = 31,
    MOVE_SEARCH_DAYS = 14
};

typedef struct holiday_date_t {
    uint8_t month;
    uint8_t day_of_month;
} holiday_date_t;

static const holiday_date_t fixed_holidays[FIXED_HOLIDAYS] = {
    {1, 1}, {3, 3}, {5, 1}, {5, 6}, {5, 24}, {9, 6}, {9, 22}, {12, 24}, {12, 25}, {12, 26},
};

static int32_t year_of(int32_t day) {
    int32_t year, month, day_of_month;
    contracts_civil_of(day, &year, &month, &day_of_month);
    return year;
}

static int32_t easter_sunday(int32_t year) {
    int32_t lunar = (COMPUTUS_LUNAR_STEP * (year % COMPUTUS_LUNAR_CYCLE) + COMPUTUS_LUNAR_BASE) % COMPUTUS_MONTH_DAYS;
    int32_t leap_part = 2 * (year % COMPUTUS_LEAP_CYCLE);
    int32_t week_part = 4 * (year % COMPUTUS_WEEK_CYCLE);
    int32_t weekly = (leap_part + week_part - lunar + COMPUTUS_WEEK_BASE) % COMPUTUS_WEEK_CYCLE;
    int32_t total = lunar + weekly + COMPUTUS_DAY_BASE;
    int32_t month = total / COMPUTUS_MONTH_LENGTH;
    int32_t day_of_month = total % COMPUTUS_MONTH_LENGTH + 1;
    return contracts_civil_day(year, month, day_of_month) + JULIAN_TO_GREGORIAN_DAYS;
}

static bool easter_day(int32_t day) {
    int32_t sunday = easter_sunday(year_of(day));
    return day >= sunday - GOOD_FRIDAY_BEFORE && day <= sunday + EASTER_MONDAY_AFTER;
}

static int32_t fixed_day(int32_t year, int32_t index) {
    return contracts_civil_day(year, fixed_holidays[index].month, fixed_holidays[index].day_of_month);
}

static bool fixed_holiday(int32_t day) {
    int32_t year = year_of(day), index;
    for (index = 0; index < FIXED_HOLIDAYS; index++) {
        if (fixed_day(year, index) == day) return true;
    }
    return false;
}

static bool weekend(int32_t day) {
    return eutime_weekday(day) >= SATURDAY;
}

static bool listed(int32_t day) {
    return fixed_holiday(day) || easter_day(day);
}

static bool taken(const int32_t *moved, int32_t count, int32_t day) {
    int32_t index;
    for (index = 0; index < count; index++) {
        if (moved[index] == day) return true;
    }
    return false;
}

static int32_t next_rest_day(const int32_t *moved, int32_t count, int32_t holiday) {
    int32_t candidate = holiday + 1, step;
    for (step = 0; step < MOVE_SEARCH_DAYS; step++) {
        if (!weekend(candidate) && !listed(candidate) && !taken(moved, count, candidate)) return candidate;
        candidate++;
    }
    return 0;
}

static bool moved_rest_day(int32_t day) {
    int32_t moved[FIXED_HOLIDAYS];
    int32_t year = year_of(day), count = 0, index;
    for (index = 0; index < FIXED_HOLIDAYS; index++) {
        int32_t holiday = fixed_day(year, index);
        if (!weekend(holiday)) continue;
        moved[count] = next_rest_day(moved, count, holiday);
        if (moved[count] == day) return true;
        count++;
    }
    return false;
}

bool contracts_public_holiday(int32_t day) {
    if (!contracts_day_ok(day)) return false;
    return listed(day) || moved_rest_day(day);
}
