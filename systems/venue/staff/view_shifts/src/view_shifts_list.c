#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static bool view_shifts_event_block(const view_shifts_subject *subject, rows *builder, size_t index) {
    view_shifts_put_block(builder, subject, &subject->scratch->events[index]);
    return true;
}

static void view_shifts_put_totals(rows *builder, const view_shifts_subject *subject, size_t events) {
    uint64_t shifts = 0;
    uint64_t open = 0;
    for (size_t index = 0; index < events; index++) {
        size_t count = view_shifts_view_of(subject, &subject->scratch->events[index]);
        shifts += count;
        for (size_t line = 0; line < count; line++) open += subject->scratch->view[line].person == 0u ? 1u : 0u;
    }
    rows_literal(builder, ", ");
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, shifts, &(words_noun){"shift", "shifts"});
    rows_literal(builder, ", ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, open);
    rows_literal(builder, " open.\n");
}

static void view_shifts_put_blocks(rows *builder, const view_shifts_subject *subject, size_t events, size_t total) {
    view_shifts_range range = {.offset = subject->answered->offset, .total = events};
    size_t shown = view_shifts_items(subject, builder, &range, view_shifts_event_block);
    if (range.offset < total) view_shifts_put_more(builder, total - range.offset - shown, "events", range.offset + shown);
    view_shifts_put_warning(builder, subject);
}

static void view_shifts_put_listing(rows *builder, const view_shifts_subject *subject, size_t events, size_t total) {
    view_shifts_put_totals(builder, subject, events);
    view_shifts_put_blocks(builder, subject, events, total);
}

static void view_shifts_put_range_title(rows *builder, size_t total, const view_shifts_span *span) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, total, &(words_noun){"event", "events"});
    rows_literal(builder, span->one_night ? " on " : " from ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, span->from_night);
    if (span->one_night) return;
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, span->to_night);
}

static view_shifts_span view_shifts_default_week(const view_shifts_subject *subject, view_shifts_span span) {
    if (!span.upcoming) return span;
    span.from_night = eutime_night(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    span.to_night = span.from_night + VIEW_SHIFTS_DEFAULT_NIGHTS - 1;
    return span;
}

static void view_shifts_put_events(rows *builder, const view_shifts_subject *subject, view_shifts_span span) {
    shifts_reader reader = view_shifts_reader(subject);
    view_shifts_span week = view_shifts_default_week(subject, span);
    venue_calendar_span window = {.from_utc = eutime_night_start_utc(week.from_night, VENUE_CALENDAR_UTC_OFFSET_S),
                                  .to_utc = eutime_night_start_utc(week.to_night + 1, VENUE_CALENDAR_UTC_OFFSET_S)};
    size_t total = shifts_events_between(&reader, &window, subject->scratch->events, VIEW_SHIFTS_EVENTS_CAP);
    size_t events = total < VIEW_SHIFTS_EVENTS_CAP ? total : VIEW_SHIFTS_EVENTS_CAP;
    view_shifts_put_range_title(builder, total, &week);
    view_shifts_put_listing(builder, subject, events, total);
}

static void view_shifts_put_one_event(rows *builder, const view_shifts_subject *subject) {
    subject->scratch->events[0] = view_shifts_event_named(subject, subject->answered->event);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "1 event");
    view_shifts_put_listing(builder, subject, 1, 1);
}

void view_shifts_fill_list(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    view_shifts_span span = {.offset = event->offset, .person = event->person, .from_night = event->from_night, .to_night = event->to_night,
                             .upcoming = event->target == STAFF_TARGET_NONE ? 1u : 0u,
                             .one_night = event->target == STAFF_TARGET_NIGHT ? 1u : 0u};
    if (event->person != 0u) {
        view_shifts_put_person_list(builder, view_subject, &span);
    } else if (event->target == STAFF_TARGET_EVENT) {
        view_shifts_put_one_event(builder, view_subject);
    } else {
        view_shifts_put_events(builder, view_subject, span);
    }
}

void view_shifts_fill_mine(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    view_shifts_span span = {.offset = view_subject->answered->offset, .person = view_subject->answered->call.ticket.person,
                             .upcoming = 1, .mine = 1};
    view_shifts_put_person_list(builder, view_subject, &span);
}
