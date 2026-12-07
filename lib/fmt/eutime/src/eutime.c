#include "lib/fmt/eutime/eutime.h"

enum {
    SECONDS_PER_DAY = 86400,
    SUMMER_SHIFT_S = 3600,
    TRANSITION_UTC_S = 3600,
    FIRST_YEAR = 1970,
    LAST_YEAR = 2199,
    FIRST_DAY = 0,
    LAST_DAY = 84005,
    BASE_LIMIT_S = 64800,
    DAYS_FROM_YEAR_ZERO_TO_1970 = 719468,
    DAYS_PER_ERA = 146097,
    EPOCH_WEEKDAY_FROM_SUNDAY = 4,
    DAYS_PER_WEEK = 7,
    EPOCH_WEEKDAY_FROM_MONDAY = 3,
    FIRST_DAY_OF_2000 = 10957,
    LAST_DAY_OF_2099 = 47481,
    FIRST_MONTH_YEAR = 2000,
    LAST_MONTH_YEAR = 2099,
    MONTH_TEXT_BYTES = 7
};

static const int64_t LAST_UTC = ((int64_t)LAST_DAY + 1) * SECONDS_PER_DAY - 1;

typedef struct civil_t {
    int32_t year;
    int32_t month;
    int32_t day;
} civil_t;

static int64_t floor_div(int64_t a, int64_t b) {
    int64_t q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}

static int64_t clamp_utc(int64_t utc) {
    if (utc < 0) {
        return 0;
    }
    return utc > LAST_UTC ? LAST_UTC : utc;
}

static int32_t clamp_day(int32_t day) {
    if (day < FIRST_DAY) {
        return FIRST_DAY;
    }
    return day > LAST_DAY ? LAST_DAY : day;
}

static int32_t clamp_base(int32_t base) {
    if (base < -BASE_LIMIT_S) {
        return -BASE_LIMIT_S;
    }
    return base > BASE_LIMIT_S ? BASE_LIMIT_S : base;
}

static int32_t day_from_civil(civil_t c) {
    int32_t y = c.month <= 2 ? c.year - 1 : c.year;
    int32_t era = y / 400;
    int32_t year_of_era = y - era * 400;
    int32_t shifted_month = c.month > 2 ? c.month - 3 : c.month + 9;
    int32_t day_of_year = (153 * shifted_month + 2) / 5 + c.day - 1;
    int32_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * DAYS_PER_ERA + day_of_era - DAYS_FROM_YEAR_ZERO_TO_1970;
}

static civil_t civil_from_day(int32_t day) {
    int32_t z = day + DAYS_FROM_YEAR_ZERO_TO_1970;
    int32_t era = z / DAYS_PER_ERA;
    int32_t doe = z - era * DAYS_PER_ERA;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int32_t mp = (5 * doy + 2) / 153;
    civil_t c;
    c.day = doy - (153 * mp + 2) / 5 + 1;
    c.month = mp < 10 ? mp + 3 : mp - 9;
    c.year = yoe + era * 400 + (c.month <= 2 ? 1 : 0);
    return c;
}

static int64_t last_sunday_transition_utc(int32_t year, int32_t month) {
    civil_t last = {year, month, 31};
    int32_t day = day_from_civil(last);
    int32_t weekday = (day + EPOCH_WEEKDAY_FROM_SUNDAY) % DAYS_PER_WEEK;
    return (int64_t)(day - weekday) * SECONDS_PER_DAY + TRANSITION_UTC_S;
}

static bool summer_in_force(int64_t utc) {
    int64_t at = clamp_utc(utc);
    int32_t year = civil_from_day((int32_t)(at / SECONDS_PER_DAY)).year;
    return at >= last_sunday_transition_utc(year, 3) && at < last_sunday_transition_utc(year, 10);
}

int32_t eutime_offset_s(int64_t utc, int32_t base_offset_s) {
    int32_t base = clamp_base(base_offset_s);
    return summer_in_force(utc) ? base + SUMMER_SHIFT_S : base;
}

static int64_t local_seconds(int64_t utc, int32_t base_offset_s) {
    int64_t at = clamp_utc(utc);
    return at + eutime_offset_s(at, base_offset_s);
}

int32_t eutime_local_day(int64_t utc, int32_t base_offset_s) {
    return (int32_t)floor_div(local_seconds(utc, base_offset_s), SECONDS_PER_DAY);
}

int32_t eutime_night(int64_t utc, int32_t base_offset_s) {
    int64_t shifted = local_seconds(utc, base_offset_s) - EUTIME_NIGHT_STARTS_AT_S;
    return (int32_t)floor_div(shifted, SECONDS_PER_DAY);
}

int64_t eutime_night_start_utc(int32_t night, int32_t base_offset_s) {
    return eutime_local_to_utc(night, EUTIME_NIGHT_STARTS_AT_S, base_offset_s);
}

int64_t eutime_local_to_utc(int32_t day, int32_t second_of_day, int32_t base_offset_s) {
    int32_t base = clamp_base(base_offset_s);
    int64_t wall = (int64_t)clamp_day(day) * SECONDS_PER_DAY + second_of_day;
    int64_t as_summer = wall - base - SUMMER_SHIFT_S;
    return summer_in_force(as_summer) ? as_summer : wall - base;
}

static bool is_leap(int32_t year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static int32_t days_in_month(int32_t year, int32_t month) {
    static const int32_t lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && is_leap(year) ? 29 : lengths[month - 1];
}

static bool read_digits(const char *p, size_t n, int32_t *value) {
    int32_t v = 0;
    size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] < '0' || p[i] > '9') {
            return false;
        }
        v = v * 10 + (p[i] - '0');
    }
    *value = v;
    return true;
}

static bool read_civil(const char *p, civil_t *c) {
    if (p[4] != '-' || p[7] != '-') {
        return false;
    }
    return read_digits(p, 4, &c->year) && read_digits(p + 5, 2, &c->month) && read_digits(p + 8, 2, &c->day);
}

static bool civil_supported(civil_t c) {
    if (c.year < FIRST_YEAR || c.year > LAST_YEAR || c.month < 1 || c.month > 12) {
        return false;
    }
    return c.day >= 1 && c.day <= days_in_month(c.year, c.month);
}

bool eutime_day_from_text(core_str_t text, int32_t *day) {
    civil_t c;
    if (day == NULL || text.ptr == NULL || text.len != EUTIME_DAY_TEXT_BYTES) {
        return false;
    }
    if (!read_civil(text.ptr, &c) || !civil_supported(c)) {
        return false;
    }
    *day = day_from_civil(c);
    return true;
}

static void write_digits(char *out, size_t n, int32_t value) {
    int32_t v = value;
    size_t i;
    for (i = n; i > 0; i--) {
        out[i - 1] = (char)('0' + v % 10);
        v /= 10;
    }
}

size_t eutime_day_to_text(int32_t day, char *out, size_t cap) {
    civil_t c;
    if (out == NULL || cap < EUTIME_DAY_TEXT_BYTES || day < FIRST_DAY || day > LAST_DAY) {
        return 0;
    }
    c = civil_from_day(day);
    write_digits(out, 4, c.year);
    out[4] = '-';
    write_digits(out + 5, 2, c.month);
    out[7] = '-';
    write_digits(out + 8, 2, c.day);
    return EUTIME_DAY_TEXT_BYTES;
}

static bool in_2000_to_2099(int32_t day) {
    return day >= FIRST_DAY_OF_2000 && day <= LAST_DAY_OF_2099;
}

int32_t eutime_month_first(int32_t day) {
    if (!in_2000_to_2099(day)) {
        return 0;
    }
    return day - civil_from_day(day).day + 1;
}

int32_t eutime_month_days(int32_t month_first) {
    civil_t date;
    if (!in_2000_to_2099(month_first)) {
        return 0;
    }
    date = civil_from_day(month_first);
    return days_in_month(date.year, date.month);
}

int32_t eutime_month_next(int32_t month_first) {
    int32_t first = eutime_month_first(month_first);
    if (first == 0) {
        return 0;
    }
    return first + eutime_month_days(first);
}

int32_t eutime_weekday(int32_t day) {
    if (!in_2000_to_2099(day)) {
        return 0;
    }
    return (day + EPOCH_WEEKDAY_FROM_MONDAY) % DAYS_PER_WEEK;
}

int32_t eutime_week_monday(int32_t day) {
    if (!in_2000_to_2099(day)) {
        return 0;
    }
    return day - eutime_weekday(day);
}

bool eutime_month_from_text(core_str_t text, int32_t *month_first) {
    civil_t month = {0, 0, 1};
    if (month_first == NULL || text.ptr == NULL || text.len != MONTH_TEXT_BYTES || text.ptr[4] != '-') {
        return false;
    }
    if (!read_digits(text.ptr, 4, &month.year) || !read_digits(text.ptr + 5, 2, &month.month)) {
        return false;
    }
    if (month.year < FIRST_MONTH_YEAR || month.year > LAST_MONTH_YEAR || month.month < 1 || month.month > 12) {
        return false;
    }
    *month_first = day_from_civil(month);
    return true;
}

size_t eutime_month_to_text(int32_t month_first, char *out, size_t cap) {
    civil_t month;
    if (out == NULL || cap < MONTH_TEXT_BYTES || !in_2000_to_2099(month_first)) {
        return 0;
    }
    month = civil_from_day(month_first);
    write_digits(out, 4, month.year);
    out[4] = '-';
    write_digits(out + 5, 2, month.month);
    return MONTH_TEXT_BYTES;
}
