#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

static const char *const calendar_view_status_words[] = {"draft", "published", "completed", "cancelled", "hidden"};

static bool calendar_view_takes_part(const calendar_event_set *core, uint8_t brand) {
    if (brand == 0 || core->brand == brand) return true;
    return brand <= VENUE_CALENDAR_BRANDS_CAP && ((core->extra_brands >> (brand - 1u)) & 1u) != 0;
}

static int32_t calendar_view_last_night(const calendar_event_set *core, int32_t first) {
    if (core->end_utc <= core->start_utc) return first;
    return eutime_night(core->end_utc - 1, VENUE_CALENDAR_UTC_OFFSET_S);
}

static bool calendar_view_matches_one(const calendar_answered *answered, const venue_calendar_entry *entry) {
    int32_t first;
    if (!calendar_view_takes_part(&entry->core, answered->brand)) return false;
    if (answered->series_given != 0 && memcmp(entry->series, answered->series_id, sizeof entry->series) != 0) return false;
    first = venue_calendar_event_night(entry);
    if (first == INT32_MIN || first > answered->last_night) return false;
    return calendar_view_last_night(&entry->core, first) >= answered->first_night;
}

size_t calendar_view_matches(const calendar_view_subject *subject) {
    venue_calendar_span everything = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    const venue_calendar_entry **events = subject->scratch->events;
    size_t count = venue_calendar_events_between(subject->calendar, &everything, events, CALENDAR_VIEW_EVENTS_CAP);
    size_t kept = 0;
    for (size_t index = 0; index < count; index++) {
        if (calendar_view_matches_one(subject->answered, events[index])) events[kept++] = events[index];
    }
    return kept;
}

static void calendar_view_put_head(rows *builder, const calendar_answered *answered, size_t total) {
    bool range = answered->outcome == CALENDAR_OUTCOME_FOUND_RANGE;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_HEAD);
    words_put_count(builder, CALENDAR_VIEW_KEY_COUNT, total, &(words_noun){"event", "events"});
    rows_literal(builder, range ? " on the nights " : " on the night of ");
    words_put_date(builder, CALENDAR_VIEW_KEY_NIGHT, answered->first_night);
    if (range) {
        rows_literal(builder, " to ");
        words_put_date(builder, CALENDAR_VIEW_KEY_NIGHT, answered->last_night);
    }
    rows_literal(builder, " (local time)");
    if (answered->offset > 0) {
        rows_literal(builder, "; showing from offset ");
        rows_unsigned(builder, CALENDAR_VIEW_KEY_OFFSET, (uint64_t)answered->offset);
    }
    rows_literal(builder, ".\n");
}

static bool calendar_view_put_series(rows *builder, const calendar_view_subject *subject, const uint8_t series[16]) {
    static const uint8_t zero[16];
    core_str_t name = venue_calendar_series_name(subject->calendar, series);
    if (memcmp(series, zero, sizeof zero) == 0) {
        rows_literal(builder, "none");
        return true;
    }
    if (name.len == 0) {
        words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, series);
        return true;
    }
    if (!calendar_view_put_plain(builder, CALENDAR_VIEW_KEY_SERIES, name)) return false;
    rows_literal(builder, " (");
    words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, series);
    rows_literal(builder, ")");
    return true;
}

static const char *calendar_view_status_word(uint8_t status) {
    size_t words = sizeof calendar_view_status_words / sizeof calendar_view_status_words[0];
    return status < words ? calendar_view_status_words[status] : "unknown";
}

static bool calendar_view_put_line(rows *builder, const calendar_view_subject *subject, const venue_calendar_entry *entry) {
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE);
    words_put_date(builder, CALENDAR_VIEW_KEY_NIGHT, venue_calendar_event_night(entry));
    rows_literal(builder, " ");
    calendar_view_put_span(builder, entry->core.start_utc, entry->core.end_utc);
    rows_literal(builder, " ");
    if (!calendar_view_put_plain(builder, CALENDAR_VIEW_KEY_NAME, calendar_view_padded(entry->name, sizeof entry->name))) return false;
    rows_literal(builder, " | series: ");
    if (!calendar_view_put_series(builder, subject, entry->series)) return false;
    rows_literal(builder, " | status: ");
    rows_literal(builder, calendar_view_status_word(entry->core.status));
    rows_literal(builder, " | id: ");
    words_put_uuid(builder, CALENDAR_VIEW_KEY_ID, entry->core.event_id);
    rows_literal(builder, "\n");
    return true;
}

static size_t calendar_view_put_lines(rows *builder, const calendar_view_subject *subject, size_t first, size_t total) {
    size_t shown = 0;
    while (first + shown < total && shown < CALENDAR_VIEW_SHOWN_MAX) {
        rows mark = *builder;
        if (!calendar_view_put_line(builder, subject, subject->scratch->events[first + shown])) {
            *subject->invalid = true;
            return shown;
        }
        if (rows_shown(builder) > CALENDAR_VIEW_TEXT_BUDGET - CALENDAR_VIEW_CLOSING_RESERVE) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

static void calendar_view_put_rest(rows *builder, size_t left, size_t next_offset) {
    words_put_count(builder, CALENDAR_VIEW_KEY_COUNT, left, &(words_noun){"more event", "more events"});
    rows_literal(builder, " not shown; call find_events again with offset ");
    rows_unsigned(builder, CALENDAR_VIEW_KEY_OFFSET, next_offset);
    rows_literal(builder, ".\n");
}

void calendar_view_fill_find(rows *builder, const void *subject) {
    const calendar_view_subject *view_subject = subject;
    size_t total = calendar_view_matches(view_subject);
    uint64_t offset = (uint64_t)view_subject->answered->offset;
    size_t shown = 0;
    calendar_view_put_head(builder, view_subject->answered, total);
    if (offset >= total) return;
    shown = calendar_view_put_lines(builder, view_subject, (size_t)offset, total);
    if (*view_subject->invalid) return;
    if ((size_t)offset + shown < total) calendar_view_put_rest(builder, total - (size_t)offset - shown, (size_t)offset + shown);
}
