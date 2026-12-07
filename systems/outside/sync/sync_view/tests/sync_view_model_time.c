#include <stdint.h>

#include "systems/outside/sync/sync_view/tests/sync_view_model.h"

enum { BASE_OFFSET = 7200, LAST_LOCAL_DAY = 84005, DAY = 86400, HOUR = 3600 };

static int64_t days_from_civil(int64_t year, int64_t month, int64_t day) {
    int64_t shifted = month <= 2 ? year - 1 : year;
    int64_t era = (shifted >= 0 ? shifted : shifted - 399) / 400;
    int64_t year_of_era = shifted - era * 400;
    int64_t day_of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

static void civil_from_days(int64_t days, int64_t *year, int64_t *month, int64_t *day) {
    int64_t shifted = days + 719468;
    int64_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    int64_t day_of_era = shifted - era * 146097;
    int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_from_march = (5 * day_of_year + 2) / 153;
    *day = day_of_year - (153 * month_from_march + 2) / 5 + 1;
    *month = month_from_march < 10 ? month_from_march + 3 : month_from_march - 9;
    *year = year_of_era + era * 400 + (*month <= 2 ? 1 : 0);
}

static int64_t last_sunday(int64_t year, int64_t month) {
    int64_t last = days_from_civil(year, month, 31);
    int64_t weekday = ((last % 7) + 7 + 4) % 7;
    return last - weekday;
}

static int64_t offset_of(int64_t utc) {
    int64_t year, month, day;
    int64_t start, end;
    civil_from_days(utc / DAY, &year, &month, &day);
    start = last_sunday(year, 3) * DAY + HOUR;
    end = last_sunday(year, 10) * DAY + HOUR;
    return utc >= start && utc < end ? BASE_OFFSET + HOUR : BASE_OFFSET;
}

static int64_t shown_of(int64_t utc) {
    int64_t last = (int64_t)LAST_LOCAL_DAY * DAY + DAY - 1 - BASE_OFFSET;
    if (utc < 0) return 0;
    return utc > last ? last : utc;
}

static void put_digits(model *out, int64_t value, int width) {
    char digits[8];
    for (int index = width - 1; index >= 0; index--) {
        digits[index] = (char)('0' + value % 10);
        value /= 10;
    }
    sync_view_model_put(out, digits, (size_t)width);
}

void sync_view_model_put_time(model *out, int64_t utc) {
    int64_t seconds = shown_of(utc);
    int64_t local = seconds + offset_of(seconds);
    int64_t year, month, day;
    civil_from_days(local / DAY, &year, &month, &day);
    put_digits(out, year, 4);
    sync_view_model_put_text(out, "-");
    put_digits(out, month, 2);
    sync_view_model_put_text(out, "-");
    put_digits(out, day, 2);
    sync_view_model_put_text(out, " ");
    put_digits(out, local % DAY / HOUR, 2);
    sync_view_model_put_text(out, ":");
    put_digits(out, local % HOUR / 60, 2);
}
