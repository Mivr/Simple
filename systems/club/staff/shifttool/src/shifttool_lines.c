#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const char k_warning[] =
    "Warning: the shift store is full (704 events); events that start now keep following their series defaults.";

_Static_assert(SHIFTS_EVENTS_CAP == 704, "the full-store warning names 704 events");

static void put_bar(const shifttool_call_t *c) {
    shifttool_put(c->text, " | ");
}

static void put_times(const shifttool_call_t *c, int64_t start_utc, int64_t end_utc) {
    shifttool_put_hm(c->text, start_utc);
    core_buf_put_char(c->text, '-');
    shifttool_put_hm(c->text, end_utc);
}

static void put_header_series(const shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]) {
    static const uint8_t zero[CLUB_ID_BYTES] = {0};
    shifttool_put(c->text, "series ");
    if (memcmp(series, zero, CLUB_ID_BYTES) == 0) {
        shifttool_put(c->text, "none");
        return;
    }
    shifttool_put_sname(c, series);
    shifttool_put(c->text, " (");
    shifttool_put_uuid(c->text, series);
    core_buf_put_char(c->text, ')');
}

void shifttool_put_header(const shifttool_call_t *c, const shifts_event_t *ev) {
    if (ev->state == SHIFTS_STATE_ORPHAN) {
        shifttool_put(c->text, "(no date) | (removed from the calendar) | event ");
    } else {
        shifttool_put_night(c, ev);
        core_buf_put_char(c->text, ' ');
        put_times(c, ev->start_utc, ev->end_utc);
        put_bar(c);
        shifttool_put_ename(c, ev);
        put_bar(c);
        put_header_series(c, ev->series);
        shifttool_put(c->text, " | event ");
    }
    shifttool_put_uuid(c->text, ev->id);
    core_buf_put_char(c->text, '\n');
}

static void put_note_of(const shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot) {
    core_str_t note = shifts_note(c->staff, ev->id, position, slot);
    if (note.len == 0) return;
    shifttool_put(c->text, " | note: ");
    core_buf_put_str(c->text, note);
}

void shifttool_put_shift(const shifttool_call_t *c, const shifts_event_t *ev, const shifts_shift_t *x) {
    shifttool_put(c->text, "  ");
    shifttool_put_key(c, x->position, x->slot);
    put_bar(c);
    if (ev->state == SHIFTS_STATE_ORPHAN) {
        shifttool_put(c->text, "no times");
    } else {
        put_times(c, x->start_utc, x->end_utc);
    }
    put_bar(c);
    shifttool_put_who(c, x->person);
    put_bar(c);
    shifttool_put_money(c->text, x->pay_cents);
    put_note_of(c, ev, x->position, x->slot);
    if (x->source == SHIFTS_ADDED) shifttool_put(c->text, " | added");
    if (x->source == SHIFTS_KEPT) shifttool_put(c->text, " | kept");
    core_buf_put_char(c->text, '\n');
}

size_t shifttool_view(shifttool_call_t *c, const shifts_event_t *ev) {
    return shifts_view(c->staff, ev, c->ctx->view, SHIFTS_PER_EVENT);
}

void shifttool_put_block(shifttool_call_t *c, const shifts_event_t *ev) {
    size_t n = shifttool_view(c, ev), i;
    shifttool_put_header(c, ev);
    if (n == 0) shifttool_line(c, "  no shifts");
    for (i = 0; i < n; i++) shifttool_put_shift(c, ev, &c->ctx->view[i]);
}

static bool overlaps(const shifttool_call_t *c, const shifts_shift_t *x) {
    return shifts_of_person(c->staff, c->cal, x->person, x->start_utc, x->end_utc, NULL, 0) > 1;
}

void shifttool_put_person_line(const shifttool_call_t *c, const shifts_person_shift_t *x) {
    bool orphan = x->event.state == SHIFTS_STATE_ORPHAN;
    if (orphan) {
        shifttool_put(c->text, "(no date)");
    } else {
        shifttool_put_night(c, &x->event);
        core_buf_put_char(c->text, ' ');
        put_times(c, x->shift.start_utc, x->shift.end_utc);
    }
    put_bar(c);
    shifttool_put_key(c, x->shift.position, x->shift.slot);
    put_bar(c);
    shifttool_put_ename(c, &x->event);
    shifttool_put(c->text, " | event ");
    shifttool_put_uuid(c->text, x->event.id);
    put_bar(c);
    shifttool_put_money(c->text, x->shift.pay_cents);
    put_note_of(c, &x->event, x->shift.position, x->shift.slot);
    if (!orphan && overlaps(c, &x->shift)) shifttool_put(c->text, " | overlaps");
    core_buf_put_char(c->text, '\n');
}

static void put_default_line(const shifttool_call_t *c, const shifts_line_t *l) {
    const shifts_position_t *p = shifts_position(c->staff, l->position);
    shifttool_put(c->text, "  ");
    shifttool_put_pos(c, l->position);
    shifttool_put(c->text, " x");
    core_buf_put_u64(c->text, l->count);
    shifttool_put(c->text, " | start ");
    shifttool_put_minutes(c->text, l->start_offset);
    shifttool_put(c->text, " | end ");
    shifttool_put_minutes(c->text, l->end_offset);
    put_bar(c);
    shifttool_put_money(c->text, p == NULL ? SHIFTS_NO_PAY : p->pay_cents);
    core_buf_put_char(c->text, '\n');
}

void shifttool_put_defaults(const shifttool_call_t *c, const shifts_series_t *d) {
    size_t i;
    shifttool_put_sname(c, d->series);
    shifttool_put(c->text, " | series ");
    shifttool_put_uuid(c->text, d->series);
    put_bar(c);
    shifttool_put_count(c->text, d->n_lines, "line", "lines");
    shifttool_put(c->text, ", ");
    shifttool_put_count(c->text, d->n_heads, "shift", "shifts");
    shifttool_put(c->text, " | since ");
    shifttool_put_day(c->text, eutime_local_day(d->since_utc, CLUB_UTC_OFFSET_S));
    core_buf_put_char(c->text, '\n');
    for (i = 0; i < d->n_lines && i < SHIFTS_LINES_CAP; i++) put_default_line(c, &d->line[i]);
}

void shifttool_put_position(const shifttool_call_t *c, const shifts_position_t *p) {
    shifttool_put(c->text, "  ");
    core_buf_put_u64(c->text, p->id);
    put_bar(c);
    shifttool_put_field(c->text, p->name, sizeof p->name);
    put_bar(c);
    shifttool_put_money(c->text, p->pay_cents);
    core_buf_put_char(c->text, '\n');
}

void shifttool_put_warning(const shifttool_call_t *c) {
    if (shifts_store_full(c->staff)) shifttool_line(c, k_warning);
}
