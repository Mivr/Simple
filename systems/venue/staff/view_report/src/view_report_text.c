#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

enum { HOURS_PER_DAY = 24, FIRST_HOUR = 12, TENS = 10 };

static const char *const short_days[VIEW_REPORT_WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const long_days[VIEW_REPORT_WEEK_DAYS] = {"Monday", "Tuesday",  "Wednesday", "Thursday",
                                                             "Friday", "Saturday", "Sunday"};

static const int64_t view_report_last_second = (int64_t)(VIEW_REPORT_SHOWN_DAY_MAX + 1) * VIEW_REPORT_SECONDS_DAY - 1;

void view_report_put_literal_line(rows *builder, const char *line) {
    rows_literal(builder, line);
    rows_literal(builder, "\n");
}

static void put_two_digits(rows *builder, uint8_t key, uint64_t value) {
    char digits[2];
    digits[0] = (char)('0' + (value / TENS) % TENS);
    digits[1] = (char)('0' + value % TENS);
    rows_text(builder, key, (core_str_t){digits, sizeof digits});
}

static int32_t shown_day(int32_t day) {
    if (day < 0) return 0;
    return day > VIEW_REPORT_SHOWN_DAY_MAX ? VIEW_REPORT_SHOWN_DAY_MAX : day;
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

void view_report_put_hour_label(rows *builder, uint32_t hour) {
    put_two_digits(builder, VIEW_REPORT_KEY_TIME, ((uint64_t)hour + FIRST_HOUR) % HOURS_PER_DAY);
    rows_literal(builder, ":00");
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
    words_put_month(builder, VIEW_REPORT_KEY_DAY, range->first_month);
    if (range->last_month == range->first_month) return;
    rows_literal(builder, " to ");
    words_put_month(builder, VIEW_REPORT_KEY_DAY, range->last_month);
}

int64_t view_report_gap_s(int64_t later, int64_t earlier) {
    if (earlier < 0 && later > INT64_MAX + earlier) return INT64_MAX;
    if (earlier > 0 && later < INT64_MIN + earlier) return INT64_MIN;
    return later - earlier;
}
