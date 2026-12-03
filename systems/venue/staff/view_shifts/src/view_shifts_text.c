#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum {
    SECONDS_MINUTE = 60,
    SECONDS_HOUR = 3600,
    SECONDS_DAY = 86400,
    THURSDAY = 3,
    WEEK_DAYS = 7,
    DAY_TEXT_BYTES = 10,
    CLOCK_BYTES = 5,
    UUID_BYTES = 36
};

static const char *const view_shifts_days[WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

static const int64_t view_shifts_last_second = (int64_t)(VIEW_SHIFTS_NIGHT_MAX + 1) * SECONDS_DAY - 1;

void view_shifts_put_money(rows *builder, int32_t cents) {
    if (cents < 0) {
        rows_literal(builder, "no pay");
        return;
    }
    rows_literal(builder, "EUR ");
    rows_cents(builder, VIEW_SHIFTS_KEY_MONEY, cents);
}

void view_shifts_put_minutes(rows *builder, int32_t minutes) {
    if (minutes >= 0) rows_literal(builder, "+");
    rows_signed(builder, VIEW_SHIFTS_KEY_NUMBER, minutes);
}

static int32_t view_shifts_clamped_day(int32_t day) {
    if (day < 0) return 0;
    return day > VIEW_SHIFTS_NIGHT_MAX ? VIEW_SHIFTS_NIGHT_MAX : day;
}

void view_shifts_put_day(rows *builder, int32_t day) {
    char shown[DAY_TEXT_BYTES + 1];
    size_t length = eutime_day_to_text(view_shifts_clamped_day(day), shown, sizeof shown);
    rows_text(builder, VIEW_SHIFTS_KEY_DAY, (core_str_t){shown, length});
}

void view_shifts_put_dow(rows *builder, int32_t day) {
    int32_t clamped = view_shifts_clamped_day(day);
    rows_literal(builder, view_shifts_days[(clamped % WEEK_DAYS + WEEK_DAYS + THURSDAY) % WEEK_DAYS]);
}

static void view_shifts_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void view_shifts_put_hm(rows *builder, int64_t utc) {
    int64_t seconds = utc < 0 ? 0 : (utc > view_shifts_last_second ? view_shifts_last_second : utc);
    int64_t local = seconds + eutime_offset_s(seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = (local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY;
    char shown[CLOCK_BYTES];
    view_shifts_two_digits(shown, second / SECONDS_HOUR);
    shown[2] = ':';
    view_shifts_two_digits(shown + 3, second % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, VIEW_SHIFTS_KEY_TIME, (core_str_t){shown, sizeof shown});
}

void view_shifts_put_span(rows *builder, int64_t start_utc, int64_t end_utc) {
    view_shifts_put_hm(builder, start_utc);
    rows_literal(builder, "-");
    view_shifts_put_hm(builder, end_utc);
}

void view_shifts_put_uuid(rows *builder, const uint8_t identity[STAFF_ID_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    char shown[UUID_BYTES];
    size_t length = 0;
    for (size_t index = 0; index < STAFF_ID_BYTES; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) shown[length++] = '-';
        shown[length++] = digits[identity[index] >> 4];
        shown[length++] = digits[identity[index] & 15u];
    }
    rows_text(builder, VIEW_SHIFTS_KEY_ID, (core_str_t){shown, length});
}

void view_shifts_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

static size_t view_shifts_field_length(const char *field, size_t capacity) {
    size_t length = 0;
    while (length < capacity && field[length] != 0) length++;
    return length;
}

void view_shifts_put_field(rows *builder, uint8_t key, const char *field, size_t capacity) {
    rows_text(builder, key, (core_str_t){field, view_shifts_field_length(field, capacity)});
}

void view_shifts_put_who(rows *builder, const view_shifts_subject *subject, uint32_t person) {
    core_str_t name = venue_people_name(subject->people, person);
    if (person == 0) {
        rows_literal(builder, "OPEN");
        return;
    }
    if (name.len != 0) {
        rows_text(builder, VIEW_SHIFTS_KEY_NAME, name);
        rows_literal(builder, " (");
    }
    rows_literal(builder, "#");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, person);
    if (name.len != 0) rows_literal(builder, ")");
}

void view_shifts_put_pos(rows *builder, const view_shifts_subject *subject, uint8_t position) {
    const shifts_position *found = shifts_position_of(subject->roster, position);
    if (found == NULL) {
        rows_literal(builder, "position ");
        rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, position);
        return;
    }
    view_shifts_put_field(builder, VIEW_SHIFTS_KEY_NAME, found->name, sizeof found->name);
}

void view_shifts_put_key(rows *builder, const view_shifts_subject *subject, uint8_t position, uint8_t slot) {
    view_shifts_put_pos(builder, subject, position);
    rows_literal(builder, " ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, slot);
}

void view_shifts_put_ename(rows *builder, const shifts_event *event) {
    if (event->calendar == NULL) {
        rows_literal(builder, "(removed from the calendar)");
        return;
    }
    if (event->calendar->name[0] == 0) {
        rows_literal(builder, "(no name)");
    } else {
        view_shifts_put_field(builder, VIEW_SHIFTS_KEY_NAME, event->calendar->name, sizeof event->calendar->name);
    }
    if (event->calendar->core.status == VIEW_SHIFTS_CANCELLED) rows_literal(builder, " (cancelled)");
}

void view_shifts_put_sname(rows *builder, const view_shifts_subject *subject, const uint8_t series[STAFF_ID_BYTES]) {
    core_str_t name = venue_calendar_series_name(subject->calendar, series);
    if (name.len == 0) {
        rows_literal(builder, "(no name)");
        return;
    }
    rows_text(builder, VIEW_SHIFTS_KEY_NAME, name);
}

bool view_shifts_zero_id(const uint8_t identity[STAFF_ID_BYTES]) {
    static const uint8_t zero[STAFF_ID_BYTES] = {0};
    return memcmp(identity, zero, STAFF_ID_BYTES) == 0;
}

void view_shifts_put_series(rows *builder, const view_shifts_subject *subject, const uint8_t series[STAFF_ID_BYTES]) {
    if (view_shifts_zero_id(series)) {
        rows_literal(builder, "none");
        return;
    }
    view_shifts_put_sname(builder, subject, series);
    rows_literal(builder, " (series ");
    view_shifts_put_uuid(builder, series);
    rows_literal(builder, ")");
}

void view_shifts_put_night(rows *builder, const shifts_event *event) {
    int32_t night = eutime_night(event->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    view_shifts_put_day(builder, night);
    rows_literal(builder, " ");
    view_shifts_put_dow(builder, night);
}
