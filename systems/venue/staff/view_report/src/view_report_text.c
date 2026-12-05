#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

enum { MONTH_TEXT_BYTES = 8, DAY_TEXT_BYTES = 10, CLOCK_BYTES = 5, MINUTES_PER_HOUR = 60, HOURS_PER_DAY = 24, FIRST_HOUR = 12, TENS = 10 };

static const char *const short_days[VIEW_REPORT_WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const long_days[VIEW_REPORT_WEEK_DAYS] = {"Monday", "Tuesday",  "Wednesday", "Thursday",
                                                             "Friday", "Saturday", "Sunday"};

static const int64_t view_report_last_second = (int64_t)(VIEW_REPORT_SHOWN_DAY_MAX + 1) * VIEW_REPORT_SECONDS_DAY - 1;

void view_report_put_literal_line(rows *builder, const char *line) {
    rows_literal(builder, line);
    rows_literal(builder, "\n");
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static void put_two_digits(rows *builder, uint8_t key, uint64_t value) {
    char digits[2];
    digits[0] = (char)('0' + (value / TENS) % TENS);
    digits[1] = (char)('0' + value % TENS);
    rows_text(builder, key, (core_str_t){digits, sizeof digits});
}

void view_report_put_hm(rows *builder, int64_t minutes) {
    uint64_t size = magnitude(minutes);
    if (minutes < 0) rows_literal(builder, "-");
    rows_unsigned(builder, VIEW_REPORT_KEY_HOURS, size / MINUTES_PER_HOUR);
    rows_literal(builder, ":");
    put_two_digits(builder, VIEW_REPORT_KEY_HOURS, size % MINUTES_PER_HOUR);
}

void view_report_put_cents(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_REPORT_KEY_MONEY, cents);
}

static int32_t shown_day(int32_t day) {
    if (day < 0) return 0;
    return day > VIEW_REPORT_SHOWN_DAY_MAX ? VIEW_REPORT_SHOWN_DAY_MAX : day;
}

void view_report_put_date(rows *builder, int32_t day) {
    char shown[DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(shown_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_REPORT_KEY_DAY, (core_str_t){shown, length});
}

void view_report_put_month(rows *builder, int32_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(shown_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_REPORT_KEY_DAY, (core_str_t){shown, length});
}

static size_t weekday_index(int32_t day) {
    int32_t weekday = eutime_weekday(shown_day(day));
    return weekday < 0 || weekday >= VIEW_REPORT_WEEK_DAYS ? 0u : (size_t)weekday;
}

void view_report_put_wkd(rows *builder, int32_t day) {
    rows_literal(builder, short_days[weekday_index(day)]);
}

void view_report_put_weekday(rows *builder, int32_t day) {
    rows_literal(builder, long_days[weekday_index(day)]);
}

int64_t view_report_clamp_utc(int64_t utc) {
    if (utc < 0) return 0;
    return utc > view_report_last_second ? view_report_last_second : utc;
}

void view_report_put_clock(rows *builder, int64_t utc) {
    int64_t seconds = view_report_clamp_utc(utc);
    int64_t local = seconds + eutime_offset_s(seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = (local % VIEW_REPORT_SECONDS_DAY + VIEW_REPORT_SECONDS_DAY) % VIEW_REPORT_SECONDS_DAY;
    char shown[CLOCK_BYTES];
    shown[0] = (char)('0' + second / VIEW_REPORT_SECONDS_HOUR / TENS % TENS);
    shown[1] = (char)('0' + second / VIEW_REPORT_SECONDS_HOUR % TENS);
    shown[2] = ':';
    shown[3] = (char)('0' + second % VIEW_REPORT_SECONDS_HOUR / VIEW_REPORT_SECONDS_MINUTE / TENS % TENS);
    shown[4] = (char)('0' + second % VIEW_REPORT_SECONDS_HOUR / VIEW_REPORT_SECONDS_MINUTE % TENS);
    rows_text(builder, VIEW_REPORT_KEY_TIME, (core_str_t){shown, sizeof shown});
}

void view_report_put_hour_label(rows *builder, uint32_t hour) {
    put_two_digits(builder, VIEW_REPORT_KEY_TIME, ((uint64_t)hour + FIRST_HOUR) % HOURS_PER_DAY);
    rows_literal(builder, ":00");
}

void view_report_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, VIEW_REPORT_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void view_report_put_name(rows *builder, const view_report_subject *subject, uint32_t person) {
    core_str_t name = venue_people_name(subject->people, person);
    if (name.len > 0) {
        rows_text(builder, VIEW_REPORT_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_REPORT_KEY_NUMBER, person);
}

void view_report_put_person(rows *builder, const view_report_subject *subject, uint32_t person) {
    view_report_put_name(builder, subject, person);
    rows_literal(builder, " (");
    rows_unsigned(builder, VIEW_REPORT_KEY_NUMBER, person);
    rows_literal(builder, ")");
}

static size_t name_length(const char *name, size_t capacity) {
    size_t length = 0;
    while (length < capacity && name[length] != 0) length++;
    return length;
}

void view_report_put_position(rows *builder, const view_report_subject *subject, uint8_t position) {
    const shifts_position *held = shifts_position_of(subject->roster, position);
    if (held != NULL) {
        rows_text(builder, VIEW_REPORT_KEY_NAME, (core_str_t){held->name, name_length(held->name, sizeof held->name)});
        return;
    }
    rows_literal(builder, "position ");
    rows_unsigned(builder, VIEW_REPORT_KEY_NUMBER, position);
}

void view_report_put_range(rows *builder, const view_report_range *range) {
    view_report_put_month(builder, range->first_month);
    if (range->last_month == range->first_month) return;
    rows_literal(builder, " to ");
    view_report_put_month(builder, range->last_month);
}

int64_t view_report_gap_s(int64_t later, int64_t earlier) {
    if (earlier < 0 && later > INT64_MAX + earlier) return INT64_MAX;
    if (earlier > 0 && later < INT64_MIN + earlier) return INT64_MIN;
    return later - earlier;
}
