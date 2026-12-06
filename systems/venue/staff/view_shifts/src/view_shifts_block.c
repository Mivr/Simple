#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static void view_shifts_put_header_series(rows *builder, const view_shifts_subject *subject, const uint8_t series[STAFF_ID_BYTES]) {
    rows_literal(builder, "series ");
    if (view_shifts_zero_id(series)) {
        rows_literal(builder, "none");
        return;
    }
    view_shifts_put_sname(builder, subject, series);
    rows_literal(builder, " (");
    words_put_uuid(builder, VIEW_SHIFTS_KEY_ID, series);
    rows_literal(builder, ")");
}

static void view_shifts_put_header(rows *builder, const view_shifts_subject *subject, const shifts_event *event) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    if (event->state == SHIFTS_STATE_ORPHAN) {
        rows_literal(builder, "(no date) | (removed from the calendar) | event ");
    } else {
        view_shifts_put_night(builder, event);
        rows_literal(builder, " ");
        view_shifts_put_span(builder, event->start_utc, event->end_utc);
        rows_literal(builder, " | ");
        view_shifts_put_ename(builder, event);
        rows_literal(builder, " | ");
        view_shifts_put_header_series(builder, subject, event->series);
        rows_literal(builder, " | event ");
    }
    words_put_uuid(builder, VIEW_SHIFTS_KEY_ID, event->identity);
    rows_literal(builder, "\n");
}

static void view_shifts_put_note_of(rows *builder, const view_shifts_subject *subject, const shifts_event *event,
                                    const shifts_shift *shift) {
    core_str_t note = shifts_note_of(subject->roster, event->identity, shift->position, shift->slot);
    if (note.len == 0) return;
    rows_literal(builder, " | note: ");
    rows_text(builder, VIEW_SHIFTS_KEY_NOTE, note);
}

static void view_shifts_put_shift_tail(rows *builder, const view_shifts_subject *subject, const shifts_event *event,
                                       const shifts_shift *shift) {
    view_shifts_put_money(builder, shift->pay_cents);
    view_shifts_put_note_of(builder, subject, event, shift);
    if (shift->source == SHIFTS_ADDED) rows_literal(builder, " | added");
    if (shift->source == SHIFTS_KEPT) rows_literal(builder, " | kept");
    rows_literal(builder, "\n");
}

static void view_shifts_put_shift(rows *builder, const view_shifts_subject *subject, const shifts_event *event,
                                  const shifts_shift *shift) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
    rows_literal(builder, "  ");
    view_shifts_put_key(builder, subject, shift->position, shift->slot);
    rows_literal(builder, " | ");
    if (event->state == SHIFTS_STATE_ORPHAN) {
        rows_literal(builder, "no times");
    } else {
        view_shifts_put_span(builder, shift->start_utc, shift->end_utc);
    }
    rows_literal(builder, " | ");
    view_shifts_put_who(builder, subject, shift->person);
    rows_literal(builder, " | ");
    view_shifts_put_shift_tail(builder, subject, event, shift);
}

size_t view_shifts_view_of(const view_shifts_subject *subject, const shifts_event *event) {
    return shifts_view(subject->roster, event, subject->scratch->view, SHIFTS_PER_EVENT);
}

void view_shifts_put_block(rows *builder, const view_shifts_subject *subject, const shifts_event *event) {
    size_t count = view_shifts_view_of(subject, event);
    view_shifts_put_header(builder, subject, event);
    if (count == 0) {
        rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
        rows_literal(builder, "  no shifts\n");
    }
    for (size_t index = 0; index < count; index++) view_shifts_put_shift(builder, subject, event, &subject->scratch->view[index]);
}

static void view_shifts_put_person_head(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
    if (item->event.state == SHIFTS_STATE_ORPHAN) {
        rows_literal(builder, "(no date)");
    } else {
        view_shifts_put_night(builder, &item->event);
        rows_literal(builder, " ");
        view_shifts_put_span(builder, item->shift.start_utc, item->shift.end_utc);
    }
    rows_literal(builder, " | ");
    view_shifts_put_key(builder, subject, item->shift.position, item->shift.slot);
    rows_literal(builder, " | ");
    view_shifts_put_ename(builder, &item->event);
    rows_literal(builder, " | event ");
    words_put_uuid(builder, VIEW_SHIFTS_KEY_ID, item->event.identity);
    rows_literal(builder, " | ");
}

void view_shifts_put_person_line(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    shifts_reader reader = view_shifts_reader(subject);
    shifts_query query = {.person = item->shift.person, .from_utc = item->shift.start_utc, .to_utc = item->shift.end_utc};
    view_shifts_put_person_head(builder, subject, item);
    view_shifts_put_money(builder, item->shift.pay_cents);
    view_shifts_put_note_of(builder, subject, &item->event, &item->shift);
    if (item->event.state != SHIFTS_STATE_ORPHAN && shifts_of_person(&reader, &query, NULL, 0) > 1u) {
        rows_literal(builder, " | overlaps");
    }
    rows_literal(builder, "\n");
}

static void view_shifts_put_default_line(rows *builder, const view_shifts_subject *subject, const shifts_line *line) {
    const shifts_position *position = shifts_position_of(subject->roster, line->position);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
    rows_literal(builder, "  ");
    view_shifts_put_pos(builder, subject, line->position);
    rows_literal(builder, " x");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, line->count);
    rows_literal(builder, " | start ");
    view_shifts_put_minutes(builder, line->start_offset);
    rows_literal(builder, " | end ");
    view_shifts_put_minutes(builder, line->end_offset);
    rows_literal(builder, " | ");
    view_shifts_put_money(builder, position == NULL ? SHIFTS_NO_PAY : position->pay_cents);
    rows_literal(builder, "\n");
}

void view_shifts_put_defaults(rows *builder, const view_shifts_subject *subject, const shifts_series *defaults) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    view_shifts_put_sname(builder, subject, defaults->series);
    rows_literal(builder, " | series ");
    words_put_uuid(builder, VIEW_SHIFTS_KEY_ID, defaults->series);
    rows_literal(builder, " | ");
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, defaults->n_lines, &(words_noun){"line", "lines"});
    rows_literal(builder, ", ");
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, defaults->n_heads, &(words_noun){"shift", "shifts"});
    rows_literal(builder, " | since ");
    words_put_date(builder, VIEW_SHIFTS_KEY_DAY, eutime_local_day(defaults->since_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    rows_literal(builder, "\n");
    for (size_t index = 0; index < defaults->n_lines && index < SHIFTS_LINES_CAP; index++) {
        view_shifts_put_default_line(builder, subject, &defaults->line[index]);
    }
}

void view_shifts_put_position(rows *builder, const shifts_position *position) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_LINE);
    rows_literal(builder, "  ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, position->number);
    rows_literal(builder, " | ");
    view_shifts_put_field(builder, VIEW_SHIFTS_KEY_NAME, position->name, sizeof position->name);
    rows_literal(builder, " | ");
    view_shifts_put_money(builder, position->pay_cents);
    rows_literal(builder, "\n");
}

void view_shifts_put_warning(rows *builder, const view_shifts_subject *subject) {
    if (!shifts_store_full(subject->roster)) return;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "Warning: the shift store is full (704 events); events that start now keep following their series defaults.\n");
}

bool view_shifts_fits(const rows *builder) {
    return rows_shown(builder) <= (uint32_t)(VIEW_SHIFTS_TEXT_BUDGET - VIEW_SHIFTS_TRAILER_RESERVE);
}

size_t view_shifts_items(const view_shifts_subject *subject, rows *builder, const view_shifts_range *range,
                         view_shifts_item_fn item) {
    size_t cursor = range->offset;
    for (; cursor < range->total; cursor++) {
        rows mark = *builder;
        if (!item(subject, builder, cursor)) break;
        if (!view_shifts_fits(builder)) {
            rows_restore(builder, &mark);
            break;
        }
    }
    return cursor > range->offset ? cursor - range->offset : 0u;
}

void view_shifts_put_more(rows *builder, size_t left, const char *what, size_t next_offset) {
    if (left == 0) return;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, "More not shown: ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, left);
    rows_literal(builder, " ");
    rows_literal(builder, what);
    rows_literal(builder, "; call again with offset ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_COUNT, next_offset);
    rows_literal(builder, ".\n");
}

shifts_event view_shifts_event_named(const view_shifts_subject *subject, const uint8_t identity[STAFF_ID_BYTES]) {
    shifts_reader reader = view_shifts_reader(subject);
    shifts_event event;
    if (shifts_event_of(&reader, identity, &event)) return event;
    memset(&event, 0, sizeof event);
    memcpy(event.identity, identity, STAFF_ID_BYTES);
    event.state = SHIFTS_STATE_ORPHAN;
    return event;
}
