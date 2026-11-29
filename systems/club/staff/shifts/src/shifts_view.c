#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

static void orphan_of(const shifts_entry_t *e, shifts_event_t *out) {
    memset(out, 0, sizeof *out);
    memcpy(out->id, e->id, CLUB_ID_BYTES);
    out->state = SHIFTS_STATE_ORPHAN;
}

static void calendar_part(const cal_slice_t *cal, const cal_entry_t *x, shifts_event_t *out) {
    out->cal = x;
    if (!cal_event_series(cal, x->core.id, out->series)) memset(out->series, 0, CLUB_ID_BYTES);
}

static void started_of(const cal_slice_t *cal, const shifts_entry_t *e, const cal_entry_t *x, shifts_event_t *out) {
    out->state = SHIFTS_STATE_STARTED;
    out->start_utc = e->start_utc;
    out->end_utc = e->end_utc;
    if (x != NULL) calendar_part(cal, x, out);
}

static void planned_of(const cal_slice_t *cal, const cal_entry_t *x, shifts_event_t *out) {
    out->state = SHIFTS_STATE_PLANNED;
    out->start_utc = x->core.start_utc;
    out->end_utc = x->core.end_utc;
    calendar_part(cal, x, out);
}

bool shifts_event(const shifts_slice_t *s, const cal_slice_t *cal, const uint8_t id[CLUB_ID_BYTES], shifts_event_t *out) {
    const shifts_entry_t *e;
    const cal_entry_t *x;
    if (s == NULL || cal == NULL || id == NULL || out == NULL) return false;
    e = shifts_entry_of(s, id);
    x = cal_event(cal, id);
    if (!shifts_known_event(x)) x = NULL;
    if (e == NULL && x == NULL) return false;
    if (x == NULL && e->state == SHIFTS_ENTRY_OPEN) {
        orphan_of(e, out);
        return true;
    }
    memset(out, 0, sizeof *out);
    memcpy(out->id, id, CLUB_ID_BYTES);
    if (e != NULL && e->state == SHIFTS_ENTRY_FROZEN) {
        started_of(cal, e, x, out);
    } else {
        planned_of(cal, x, out);
    }
    return true;
}

static bool shift_before(const shifts_shift_t *a, const shifts_shift_t *b) {
    if (a->position != b->position) return a->position < b->position;
    return a->slot < b->slot;
}

static void insert_shift(const shifts_shift_t *x, shifts_shift_t *out, size_t n, size_t cap) {
    size_t at = n < cap ? n : cap;
    while (at > 0 && shift_before(x, &out[at - 1])) {
        if (at < cap) out[at] = out[at - 1];
        at--;
    }
    if (at < cap) out[at] = *x;
}

void shifts_shift_of(const shifts_scope_t *sc, const shifts_item_t *it, shifts_shift_t *out) {
    memset(out, 0, sizeof *out);
    out->position = it->position;
    out->slot = it->slot;
    out->source = it->source;
    out->flags = it->flags;
    out->person = it->person;
    out->pay_cents = it->pay_cents;
    out->start_offset = it->start_offset;
    out->end_offset = it->end_offset;
    if (sc->state == SHIFTS_STATE_ORPHAN) return;
    out->start_utc = sc->start_utc + 60 * (int64_t)it->start_offset;
    out->end_utc = sc->end_utc + 60 * (int64_t)it->end_offset;
}

size_t shifts_view(const shifts_slice_t *s, const shifts_event_t *ev, shifts_shift_t *out, size_t cap) {
    shifts_scope_t sc;
    shifts_walk_t w;
    shifts_item_t it;
    size_t n = 0;
    if (s == NULL || ev == NULL || out == NULL || cap == 0) return 0;
    shifts_scope_of(s, ev, &sc);
    shifts_walk_start(&w, &sc);
    while (shifts_walk_next(&w, &it)) {
        shifts_shift_t x;
        shifts_shift_of(&sc, &it, &x);
        insert_shift(&x, out, n, cap);
        n++;
    }
    return n < cap ? n : cap;
}

size_t shifts_orphans(const shifts_slice_t *s, const cal_slice_t *cal, shifts_event_t *out, size_t cap) {
    size_t n = 0;
    uint32_t i;
    if (s == NULL || cal == NULL || (out == NULL && cap != 0)) return 0;
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        const shifts_entry_t *e = &s->event[i];
        if (e->state != SHIFTS_ENTRY_OPEN || shifts_known_event(cal_event(cal, e->id))) continue;
        if (n < cap) orphan_of(e, &out[n]);
        n++;
    }
    return n;
}
