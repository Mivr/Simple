#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum {
    SECONDS_MINUTE = 60,
    SECONDS_HOUR = 3600,
    SECONDS_DAY = 86400,
    MINUTES_HOUR = 60,
    CLOCK_BYTES = 5,
    LAST_DAY = CALENDAR_NIGHT_MAX
};

static const int64_t last_second_of_9999 = 253402300799;
static const int64_t last_local_second = (int64_t)(LAST_DAY + 1) * SECONDS_DAY - 1;
static const int64_t days_from_year_0_to_1970 = 719468;

typedef struct {
    int64_t year;
    int64_t month;
    int64_t day;
} calendar_view_civil;

typedef struct {
    int32_t day;
    int32_t minute;
} calendar_view_clock;

int64_t calendar_view_seconds_of(int64_t time_us) {
    const int64_t microseconds = 1000000;
    if (time_us == INT64_MIN) return 0;
    return time_us / microseconds;
}

static int64_t calendar_view_clamped(int64_t seconds, int64_t last) {
    if (seconds < 0) return 0;
    return seconds > last ? last : seconds;
}

static calendar_view_civil calendar_view_civil_of(int64_t days_since_1970) {
    int64_t shifted = days_since_1970 + days_from_year_0_to_1970;
    int64_t era = shifted / 146097;
    int64_t day_of_era = shifted - era * 146097;
    int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_from_march = (5 * day_of_year + 2) / 153;
    calendar_view_civil civil;
    civil.day = day_of_year - (153 * month_from_march + 2) / 5 + 1;
    civil.month = month_from_march < 10 ? month_from_march + 3 : month_from_march - 9;
    civil.year = year_of_era + era * 400 + (civil.month <= 2 ? 1 : 0);
    return civil;
}

static void calendar_view_digits(char *out, int64_t value, int width) {
    for (int index = width - 1; index >= 0; index--) {
        out[index] = (char)('0' + value % 10);
        value /= 10;
    }
}

void calendar_view_iso(char out[CALENDAR_VIEW_ISO_BYTES], int64_t seconds) {
    int64_t clamped = calendar_view_clamped(seconds, last_second_of_9999);
    int64_t second_of_day = clamped % SECONDS_DAY;
    calendar_view_civil civil = calendar_view_civil_of(clamped / SECONDS_DAY);
    calendar_view_digits(out, civil.year, 4);
    out[4] = '-';
    calendar_view_digits(out + 5, civil.month, 2);
    out[7] = '-';
    calendar_view_digits(out + 8, civil.day, 2);
    out[10] = 'T';
    calendar_view_digits(out + 11, second_of_day / SECONDS_HOUR, 2);
    out[13] = ':';
    calendar_view_digits(out + 14, second_of_day % SECONDS_HOUR / SECONDS_MINUTE, 2);
    out[16] = ':';
    calendar_view_digits(out + 17, second_of_day % SECONDS_MINUTE, 2);
    out[19] = 'Z';
}

void calendar_view_put_day(rows *builder, uint8_t key, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    int32_t clamped = day < 0 ? 0 : (day > LAST_DAY ? LAST_DAY : day);
    size_t length = eutime_day_to_text(clamped, shown, sizeof shown);
    rows_text(builder, key, (core_str_t){shown, length});
}

static calendar_view_clock calendar_view_clock_of(int64_t utc) {
    int64_t seconds = calendar_view_clamped(utc, last_local_second);
    int64_t local = seconds + eutime_offset_s(seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    calendar_view_clock clock;
    if (local > last_local_second) local = last_local_second;
    clock.day = (int32_t)(local / SECONDS_DAY);
    clock.minute = (int32_t)(local % SECONDS_DAY / SECONDS_MINUTE);
    return clock;
}

static void calendar_view_put_clock(rows *builder, int32_t minute) {
    char shown[CLOCK_BYTES];
    calendar_view_digits(shown, minute / MINUTES_HOUR, 2);
    shown[2] = ':';
    calendar_view_digits(shown + 3, minute % MINUTES_HOUR, 2);
    rows_text(builder, CALENDAR_VIEW_KEY_SPAN, (core_str_t){shown, sizeof shown});
}

void calendar_view_put_span(rows *builder, int64_t start_utc, int64_t end_utc) {
    calendar_view_clock start = calendar_view_clock_of(start_utc);
    calendar_view_clock end = calendar_view_clock_of(end_utc);
    calendar_view_put_clock(builder, start.minute);
    rows_literal(builder, "-");
    if (end.day != start.day && end.day != start.day + 1) {
        calendar_view_put_day(builder, CALENDAR_VIEW_KEY_SPAN, end.day);
        rows_literal(builder, " ");
    }
    calendar_view_put_clock(builder, end.minute);
}
