#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

enum { WEEK_DAYS = 7 };

static const char *const view_records_weekdays[WEEK_DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

static const char *const view_records_kinds[] = {"none", "part_time", "full_time", "owner", "civil"};

static const char *const view_records_rules[VIEW_RECORDS_RULES] = {
    NULL, "SHIFT_TOO_LONG", "REST_SHORT", "WEEKLY_REST_SHORT", "WEEK_TOO_LONG", "ABOVE_NORM", "BELOW_NORM",
    "OUTSIDE_CONTRACT", "NO_MEDICAL", "NOT_REGISTERED", "NOT_DECLARED", "CIVIL_ON_SHIFT", "NOT_APPROVED",
    "TIMES_NOT_CONFIRMED", "APPROVED_LATE", "CHANGED_SINCE_APPROVAL"};

const char *view_records_kind_word(uint8_t kind) {
    if (kind >= sizeof view_records_kinds / sizeof view_records_kinds[0]) return "none";
    return view_records_kinds[kind];
}

const char *view_records_rule_word(uint8_t rule) {
    if (rule == 0 || rule >= VIEW_RECORDS_RULES) return "UNKNOWN_RULE";
    return view_records_rules[rule];
}

void view_records_put_weekday(rows *builder, int32_t day) {
    int32_t weekday = eutime_weekday(day);
    rows_literal(builder, view_records_weekdays[weekday < 0 || weekday >= WEEK_DAYS ? 0 : weekday]);
}

void view_records_put_span(rows *builder, int64_t start_utc, int64_t end_utc) {
    words_put_clock(builder, VIEW_RECORDS_KEY_TIME, start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    rows_literal(builder, ";");
    words_put_clock(builder, VIEW_RECORDS_KEY_TIME, end_utc, VENUE_CALENDAR_UTC_OFFSET_S);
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
