#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

enum {
    SECONDS_MINUTE = 60,
    SECONDS_HOUR = 3600,
    SECONDS_DAY = 86400,
    MINUTES_HOUR = 60,
    WEEK_DAYS = 7,
    MONTH_TEXT_BYTES = 8,
    CLOCK_BYTES = 5,
    TENS = 10
};

static const char *const view_records_weekdays[WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

static const char *const view_records_kinds[] = {"none", "part_time", "full_time", "owner", "civil"};

static const char *const view_records_rules[VIEW_RECORDS_RULES] = {
    NULL, "SHIFT_TOO_LONG", "REST_SHORT", "WEEKLY_REST_SHORT", "WEEK_TOO_LONG", "ABOVE_NORM", "BELOW_NORM",
    "OUTSIDE_CONTRACT", "NO_MEDICAL", "NOT_REGISTERED", "NOT_DECLARED", "CIVIL_ON_SHIFT", "NOT_APPROVED",
    "TIMES_NOT_CONFIRMED", "APPROVED_LATE", "CHANGED_SINCE_APPROVAL"};

static const int64_t view_records_last_second = (int64_t)(VIEW_RECORDS_NIGHT_MAX + 1) * SECONDS_DAY - 1;

const char *view_records_kind_word(uint8_t kind) {
    if (kind >= sizeof view_records_kinds / sizeof view_records_kinds[0]) return "none";
    return view_records_kinds[kind];
}

const char *view_records_rule_word(uint8_t rule) {
    if (rule == 0 || rule >= VIEW_RECORDS_RULES) return "UNKNOWN_RULE";
    return view_records_rules[rule];
}

int32_t view_records_clamped_day(int32_t day) {
    if (day < 0) return 0;
    return day > VIEW_RECORDS_NIGHT_MAX ? VIEW_RECORDS_NIGHT_MAX : day;
}

void view_records_put_date(rows *builder, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(view_records_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_RECORDS_KEY_DAY, (core_str_t){shown, length});
}

void view_records_put_month(rows *builder, int32_t day) {
    char shown[MONTH_TEXT_BYTES];
    size_t length = eutime_month_to_text(eutime_month_first(view_records_clamped_day(day)), shown, sizeof shown);
    rows_text(builder, VIEW_RECORDS_KEY_DAY, (core_str_t){shown, length});
}

void view_records_put_weekday(rows *builder, int32_t day) {
    int32_t weekday = eutime_weekday(day);
    rows_literal(builder, view_records_weekdays[weekday < 0 || weekday >= WEEK_DAYS ? 0 : weekday]);
}

static void view_records_two_digits(char *out, uint64_t value) {
    out[0] = (char)('0' + (value / TENS) % TENS);
    out[1] = (char)('0' + value % TENS);
}

void view_records_put_hm(rows *builder, int64_t minutes) {
    uint64_t size = minutes < 0 ? (uint64_t)0 - (uint64_t)minutes : (uint64_t)minutes;
    char digits[2];
    view_records_two_digits(digits, size % MINUTES_HOUR);
    if (minutes < 0) rows_literal(builder, "-");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, size / MINUTES_HOUR);
    rows_literal(builder, ":");
    rows_text(builder, VIEW_RECORDS_KEY_TIME, (core_str_t){digits, sizeof digits});
}

void view_records_put_clock(rows *builder, int64_t utc) {
    int64_t seconds = utc < 0 ? 0 : (utc > view_records_last_second ? view_records_last_second : utc);
    int64_t local = seconds + eutime_offset_s(seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = (local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY;
    char shown[CLOCK_BYTES];
    view_records_two_digits(shown, (uint64_t)(second / SECONDS_HOUR));
    shown[2] = ':';
    view_records_two_digits(shown + 3, (uint64_t)(second % SECONDS_HOUR / SECONDS_MINUTE));
    rows_text(builder, VIEW_RECORDS_KEY_TIME, (core_str_t){shown, sizeof shown});
}

void view_records_put_span(rows *builder, int64_t start_utc, int64_t end_utc) {
    view_records_put_clock(builder, start_utc);
    rows_literal(builder, ";");
    view_records_put_clock(builder, end_utc);
}

void view_records_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, VIEW_RECORDS_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void view_records_put_name(rows *builder, const view_records_subject *subject, uint32_t person) {
    core_str_t name = venue_people_name(subject->people, person);
    if (name.len > 0) {
        rows_text(builder, VIEW_RECORDS_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, person);
}

void view_records_put_person(rows *builder, const view_records_subject *subject, uint32_t person) {
    view_records_put_name(builder, subject, person);
    rows_literal(builder, " (");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, person);
    rows_literal(builder, ")");
}

void view_records_put_field(rows *builder, const char *field, size_t capacity) {
    size_t length = 0;
    while (length < capacity && field[length] != 0) length++;
    rows_text(builder, VIEW_RECORDS_KEY_NAME, (core_str_t){field, length});
}

void view_records_put_position(rows *builder, const view_records_subject *subject, uint8_t position) {
    const shifts_position *held = shifts_position_of(subject->roster, position);
    if (held != NULL) {
        view_records_put_field(builder, held->name, sizeof held->name);
        return;
    }
    rows_literal(builder, "position ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, position);
}
