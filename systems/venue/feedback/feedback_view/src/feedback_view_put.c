#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { SECONDS_MINUTE = 60, SECONDS_HOUR = 3600, SECONDS_DAY = 86400, PERSON_WORD_BYTES = 7 };

static const char *const feature_words[] = {"unknown", "idea", "accepted", "planned", "in_progress",
                                            "implemented", "declined", "duplicate", "withdrawn"};
static const char *const bug_words[] = {"unknown", "reported", "confirmed", "planned", "in_progress",
                                        "fixed", "declined", "duplicate", "withdrawn"};

static int64_t feedback_view_clamped(int64_t utc) {
    const int64_t last_utc = 7258107599;
    if (utc < 0) return 0;
    return utc > last_utc ? last_utc : utc;
}

void feedback_view_put_id(rows *builder, uint32_t request) {
    rows_literal(builder, "R-");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_REQUEST, request);
}

void feedback_view_put_date(rows *builder, int64_t utc) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    int64_t moment = feedback_view_clamped(utc);
    int32_t day = eutime_local_day(moment, VENUE_CALENDAR_UTC_OFFSET_S);
    size_t length = eutime_day_to_text(day, shown, sizeof shown);
    rows_text(builder, FEEDBACK_VIEW_KEY_DATE, (core_str_t){shown, length});
}

static void feedback_view_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void feedback_view_put_time(rows *builder, int64_t utc) {
    char shown[FEEDBACK_VIEW_TIME_BYTES];
    int64_t moment = feedback_view_clamped(utc);
    int64_t local = moment + eutime_offset_s(moment, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second_of_day = local % SECONDS_DAY;
    int32_t day = eutime_local_day(moment, VENUE_CALENDAR_UTC_OFFSET_S);
    size_t length = eutime_day_to_text(day, shown, sizeof shown);
    shown[length++] = ' ';
    feedback_view_two_digits(shown + length, second_of_day / SECONDS_HOUR);
    shown[length + 2] = ':';
    feedback_view_two_digits(shown + length + 3, second_of_day % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, FEEDBACK_VIEW_KEY_TIME, (core_str_t){shown, length + 5});
}

void feedback_view_put_name(rows *builder, const venue_people_people *people, uint32_t person) {
    core_str_t name = venue_people_name(people, person);
    if (name.len > 0) {
        rows_text(builder, FEEDBACK_VIEW_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_PERSON, person);
}

static size_t feedback_view_digits(uint64_t number) {
    size_t digits = 1;
    while (number >= 10) {
        number /= 10;
        digits++;
    }
    return digits;
}

size_t feedback_view_name_bytes(const venue_people_people *people, uint32_t person) {
    core_str_t name = venue_people_name(people, person);
    if (name.len > 0) return name.len;
    return PERSON_WORD_BYTES + feedback_view_digits(person);
}

void feedback_view_put_indented(rows *builder, uint8_t key, core_str_t text) {
    size_t start = 0;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] != '\n') continue;
        rows_text(builder, key, (core_str_t){text.ptr + start, place + 1 - start});
        rows_literal(builder, "  ");
        start = place + 1;
    }
    if (start < text.len) rows_text(builder, key, (core_str_t){text.ptr + start, text.len - start});
}

size_t feedback_view_indented_bytes(core_str_t text) {
    size_t bytes = text.len;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\n') bytes += 2;
    }
    return bytes;
}

void feedback_view_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1 ? one : many);
}

const char *feedback_view_kind_word(uint8_t kind) {
    return kind == FEEDBACK_KIND_BUG ? "bug" : "feature";
}

const char *feedback_view_status_word(uint8_t kind, uint8_t status) {
    if (status > FEEDBACK_STATUS_WITHDRAWN) status = 0;
    return kind == FEEDBACK_KIND_BUG ? bug_words[status] : feature_words[status];
}

void feedback_view_put_status_of(rows *builder, const requests_entry *entry) {
    rows_literal(builder, feedback_view_status_word(entry->kind, entry->status));
    if (entry->status != FEEDBACK_STATUS_DUPLICATE || entry->duplicate_of == 0) return;
    rows_literal(builder, " of ");
    feedback_view_put_id(builder, entry->duplicate_of);
}
