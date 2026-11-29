#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

static void item_of_row(const shifts_scope_t *sc, const shifts_row_t *row, shifts_item_t *out) {
    memset(out, 0, sizeof *out);
    out->position = row->position;
    out->slot = row->slot;
    out->flags = row->flags;
    out->person = row->person;
    out->start_offset = row->start_offset;
    out->end_offset = row->end_offset;
    out->pay_cents = (row->flags & SHIFTS_ROW_PAY_FIXED) != 0 ? row->pay_cents : shifts_position_pay(sc->s, row->position);
}

static bool overlay_default(const shifts_row_t *row, const shifts_line_t *line, shifts_item_t *out) {
    if ((row->flags & SHIFTS_ROW_REMOVED) != 0) return false;
    out->source = SHIFTS_FROM_DEFAULTS;
    if ((row->flags & SHIFTS_ROW_TIMES_FIXED) == 0) {
        out->start_offset = line->start_offset;
        out->end_offset = line->end_offset;
    }
    return true;
}

bool shifts_classify(const shifts_scope_t *sc, const shifts_row_t *row, shifts_item_t *out) {
    const shifts_line_t *line = NULL;
    bool added = (row->flags & SHIFTS_ROW_ADDED) != 0;
    item_of_row(sc, row, out);
    if (sc->state == SHIFTS_STATE_STARTED) {
        out->source = added ? SHIFTS_ADDED : SHIFTS_FROM_DEFAULTS;
        return true;
    }
    if (sc->defaults != NULL) line = shifts_find_head(sc->defaults, row->position, row->slot);
    if (line != NULL) return overlay_default(row, line, out);
    if (added) {
        out->source = SHIFTS_ADDED;
        return true;
    }
    out->source = SHIFTS_KEPT;
    return row->person != 0;
}

void shifts_walk_start(shifts_walk_t *w, const shifts_scope_t *sc) {
    memset(w, 0, sizeof *w);
    w->scope = *sc;
}

static bool next_head(shifts_walk_t *w, shifts_item_t *out) {
    const shifts_series_t *d = w->scope.defaults;
    while (d != NULL && w->head < d->n_heads && w->taken < SHIFTS_PER_EVENT) {
        if (!shifts_head_at(d, w->head++, out)) return false;
        if (shifts_row_at(w->scope.entry, out->position, out->slot) != SHIFTS_NOT_FOUND) continue;
        out->source = SHIFTS_FROM_DEFAULTS;
        out->pay_cents = shifts_position_pay(w->scope.s, out->position);
        w->taken++;
        return true;
    }
    return false;
}

bool shifts_walk_next(shifts_walk_t *w, shifts_item_t *out) {
    const shifts_entry_t *e = w->scope.entry;
    while (e != NULL && w->row < e->n_rows && w->row < SHIFTS_PER_EVENT) {
        const shifts_row_t *r = &e->row[w->row++];
        if (shifts_classify(&w->scope, r, out)) {
            w->taken++;
            return true;
        }
    }
    return next_head(w, out);
}

void shifts_scope_of(const shifts_slice_t *s, const shifts_event_t *ev, shifts_scope_t *out) {
    memset(out, 0, sizeof *out);
    out->s = s;
    out->entry = shifts_entry_of(s, ev->id);
    out->state = ev->state;
    out->start_utc = ev->start_utc;
    out->end_utc = ev->end_utc;
    if (ev->state == SHIFTS_STATE_PLANNED) out->defaults = shifts_applying(s, ev->series, ev->start_utc);
}

bool shifts_scope_for(const shifts_slice_t *s, const cal_slice_t *cal, const uint8_t id[CLUB_ID_BYTES],
                      shifts_scope_t *out) {
    shifts_event_t ev;
    if (!shifts_event(s, cal, id, &ev)) {
        memset(out, 0, sizeof *out);
        out->s = s;
        return false;
    }
    shifts_scope_of(s, &ev, out);
    return true;
}
