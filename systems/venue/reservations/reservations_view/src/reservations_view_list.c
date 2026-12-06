#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

static reservations_view_walk reservations_view_start(rows *builder, const reservations_view_subject *subject) {
    reservations_view_walk walk = {.subject = subject, .builder = builder, .offset = subject->answered->offset,
                                   .with_cancelled = subject->answered->include_cancelled != 0};
    return walk;
}

static void reservations_view_list_event(rows *builder, const reservations_view_subject *subject) {
    reservations_view_walk walk = reservations_view_start(builder, subject);
    uint64_t total = reservations_view_event_total(subject, subject->answered->event, walk.with_cancelled);
    reservations_view_walk_event(&walk, subject->answered->event);
    reservations_view_put_closing(&walk, total);
}

static uint64_t reservations_view_night_total(const reservations_view_subject *subject, size_t count, bool with_cancelled) {
    uint64_t total = 0;
    for (size_t index = 0; index < count; index++) {
        total += reservations_view_event_total(subject, subject->scratch->events[index]->core.event_id, with_cancelled);
    }
    return total;
}

static void reservations_view_night_head(rows *builder, const reservations_view_subject *subject, uint64_t total, size_t count) {
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_HEAD);
    words_put_count(builder, RESERVATIONS_VIEW_KEY_COUNT, total, &(words_noun){"reservation", "reservations"});
    rows_literal(builder, " on ");
    reservations_view_put_day(builder, RESERVATIONS_VIEW_KEY_NIGHT, subject->answered->night);
    rows_literal(builder, " in ");
    words_put_count(builder, RESERVATIONS_VIEW_KEY_COUNT, count, &(words_noun){"event", "events"});
    rows_literal(builder, ".\n");
}

static void reservations_view_no_events(rows *builder, int32_t night) {
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_HEAD);
    rows_literal(builder, "No events on ");
    reservations_view_put_day(builder, RESERVATIONS_VIEW_KEY_NIGHT, night);
    rows_literal(builder, ".\n");
}

static size_t reservations_view_night_events(const reservations_view_subject *subject) {
    return venue_calendar_events_on_night(subject->calendar, subject->answered->night, subject->scratch->events,
                                          RESERVATIONS_VIEW_EVENTS_CAP);
}

uint64_t reservations_view_list_total(const reservations_view_subject *subject) {
    bool with_cancelled = subject->answered->include_cancelled != 0;
    if (subject->answered->target == RESERVATIONS_TARGET_NIGHT) {
        return reservations_view_night_total(subject, reservations_view_night_events(subject), with_cancelled);
    }
    return reservations_view_event_total(subject, subject->answered->event, with_cancelled);
}

void reservations_view_fill_offset(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    uint64_t total = reservations_view_list_total(view_subject);
    rows_begin(builder, RESERVATIONS_VIEW_SHAPE_TEXT);
    rows_literal(builder, "offset: expected an integer from 0 to ");
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_OFFSET, total > 0 ? total - 1 : 0);
    rows_literal(builder, "\n");
}

bool reservations_view_offset_fits(const reservations_view_subject *subject) {
    uint64_t total = reservations_view_list_total(subject);
    return subject->answered->offset <= (total > 0 ? total - 1 : 0);
}

static void reservations_view_list_night(rows *builder, const reservations_view_subject *subject) {
    reservations_view_walk walk = reservations_view_start(builder, subject);
    size_t count = reservations_view_night_events(subject);
    uint64_t total = reservations_view_night_total(subject, count, walk.with_cancelled);
    if (count == 0) {
        reservations_view_no_events(builder, subject->answered->night);
        return;
    }
    reservations_view_night_head(builder, subject, total, count);
    for (size_t index = 0; index < count; index++) {
        reservations_view_walk_event(&walk, subject->scratch->events[index]->core.event_id);
    }
    reservations_view_put_closing(&walk, total);
}

void reservations_view_fill_list(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    if (view_subject->answered->target == RESERVATIONS_TARGET_NIGHT) {
        reservations_view_list_night(builder, view_subject);
    } else {
        reservations_view_list_event(builder, view_subject);
    }
}

void reservations_view_fill_get(rows *builder, const void *subject) {
    const reservations_view_subject *view_subject = subject;
    (void)reservations_view_put_block(builder, view_subject, view_subject->answered->reservation);
}
