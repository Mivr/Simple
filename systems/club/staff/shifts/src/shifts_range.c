#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

typedef struct {
    const shifts_slice_t *s;
    const cal_slice_t *cal;
    int64_t from_utc;
    int64_t to_utc;
    shifts_event_t *out;
    size_t cap;
    size_t n;
    size_t considered;
} range_t;

static bool event_before(const shifts_event_t *a, const shifts_event_t *b) {
    if (a->start_utc != b->start_utc) return a->start_utc < b->start_utc;
    return memcmp(a->id, b->id, CLUB_ID_BYTES) < 0;
}

static void insert_event(range_t *r, const shifts_event_t *x) {
    size_t at = r->n < r->cap ? r->n : r->cap;
    if (x->start_utc < r->from_utc || x->start_utc >= r->to_utc) return;
    while (at > 0 && event_before(x, &r->out[at - 1])) {
        if (at < r->cap) r->out[at] = r->out[at - 1];
        at--;
    }
    if (at < r->cap) r->out[at] = *x;
    r->n++;
}

static bool take_calendar_event(void *ctx, const cal_entry_t *x) {
    range_t *r = ctx;
    shifts_event_t ev;
    if (r->considered >= SHIFTS_RANGE_CAP) return false;
    r->considered++;
    if (shifts_event(r->s, r->cal, x->core.id, &ev)) insert_event(r, &ev);
    return true;
}

static void take_started_left(range_t *r) {
    uint32_t i;
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        const shifts_entry_t *e = &r->s->event[i];
        shifts_event_t ev;
        if (e->state != SHIFTS_ENTRY_FROZEN || shifts_known_event(cal_event(r->cal, e->id))) continue;
        if (shifts_event(r->s, r->cal, e->id, &ev)) insert_event(r, &ev);
    }
}

size_t shifts_events_between(const shifts_slice_t *s, const cal_slice_t *cal, int64_t from_utc, int64_t to_utc,
                             shifts_event_t *out, size_t cap) {
    range_t r;
    if (s == NULL || cal == NULL || (out == NULL && cap != 0) || from_utc >= to_utc) return 0;
    memset(&r, 0, sizeof r);
    r.s = s;
    r.cal = cal;
    r.from_utc = from_utc;
    r.to_utc = to_utc;
    r.out = out;
    r.cap = cap;
    shifts_scan(cal, from_utc, to_utc, take_calendar_event, &r);
    take_started_left(&r);
    return r.n;
}

typedef struct {
    uint32_t person;
    int64_t from_utc;
    int64_t to_utc;
    shifts_person_shift_t *out;
    size_t cap;
    size_t n;
} mine_t;

static bool mine_before(const shifts_person_shift_t *a, const shifts_person_shift_t *b) {
    int order;
    if (a->shift.start_utc != b->shift.start_utc) return a->shift.start_utc < b->shift.start_utc;
    order = memcmp(a->event.id, b->event.id, CLUB_ID_BYTES);
    if (order != 0) return order < 0;
    if (a->shift.position != b->shift.position) return a->shift.position < b->shift.position;
    return a->shift.slot < b->shift.slot;
}

static void insert_mine(mine_t *m, const shifts_person_shift_t *x) {
    size_t at = m->n < m->cap ? m->n : m->cap;
    while (at > 0 && mine_before(x, &m->out[at - 1])) {
        if (at < m->cap) m->out[at] = m->out[at - 1];
        at--;
    }
    if (at < m->cap) m->out[at] = *x;
    m->n++;
}

static bool holds_row_of(const shifts_entry_t *e, uint32_t person) {
    uint32_t i;
    for (i = 0; i < e->n_rows && i < SHIFTS_PER_EVENT; i++) {
        if (e->row[i].person == person) return true;
    }
    return false;
}

static void take_shifts_of(const shifts_slice_t *s, mine_t *m, const shifts_event_t *ev) {
    shifts_scope_t sc;
    shifts_walk_t w;
    shifts_item_t it;
    shifts_person_shift_t x;
    shifts_scope_of(s, ev, &sc);
    shifts_walk_start(&w, &sc);
    while (shifts_walk_next(&w, &it)) {
        if (it.person != m->person) continue;
        x.event = *ev;
        shifts_shift_of(&sc, &it, &x.shift);
        if (x.shift.start_utc < m->to_utc && x.shift.end_utc > m->from_utc) insert_mine(m, &x);
    }
}

size_t shifts_of_person(const shifts_slice_t *s, const cal_slice_t *cal, uint32_t person, int64_t from_utc,
                        int64_t to_utc, shifts_person_shift_t *out, size_t cap) {
    mine_t m = {person, from_utc, to_utc, out, cap, 0};
    uint32_t i;
    if (s == NULL || cal == NULL || person == 0 || (out == NULL && cap != 0)) return 0;
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        const shifts_entry_t *e = &s->event[i];
        shifts_event_t ev;
        if (e->state == SHIFTS_ENTRY_FREE || !holds_row_of(e, person)) continue;
        if (!shifts_event(s, cal, e->id, &ev) || ev.state == SHIFTS_STATE_ORPHAN) continue;
        take_shifts_of(s, &m, &ev);
    }
    return m.n;
}
