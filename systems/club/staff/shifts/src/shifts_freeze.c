#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

typedef struct {
    const shifts_slice_t *s;
    const cal_slice_t *cal;
    const ev_t *tick;
    rx_emit_t *out;
    uint32_t free_entries;
} freeze_t;

static const ev_type_t *tick_row(void) {
    size_t i;
    for (i = 0; i < club_root_n_types; i++) {
        if (club_root_types[i].id == CLUB_TICK) return &club_root_types[i];
    }
    return NULL;
}

static bool has_a_shift(const shifts_slice_t *s, const shifts_entry_t *e, const shifts_frozen_t *f) {
    shifts_scope_t sc;
    shifts_walk_t w;
    shifts_item_t it;
    memset(&sc, 0, sizeof sc);
    sc.s = s;
    sc.entry = e;
    sc.defaults = shifts_applying(s, f->series, f->start_utc);
    sc.state = SHIFTS_STATE_PLANNED;
    shifts_walk_start(&w, &sc);
    return shifts_walk_next(&w, &it);
}

static bool room_left(freeze_t *f) {
    return f->out->n < SHIFTS_FREEZE_PER_TICK && f->out->n < f->out->cap;
}

static bool freeze_one(void *ctx, const cal_entry_t *x) {
    freeze_t *f = ctx;
    const shifts_entry_t *e = shifts_entry_of(f->s, x->core.id);
    shifts_frozen_t fact;
    if (!room_left(f)) return false;
    if (e != NULL && e->state == SHIFTS_ENTRY_FROZEN) return true;
    if (e == NULL && f->free_entries == 0) return true;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.event, x->core.id, CLUB_ID_BYTES);
    if (!cal_event_series(f->cal, x->core.id, fact.series)) memset(fact.series, 0, CLUB_ID_BYTES);
    fact.start_utc = x->core.start_utc;
    fact.end_utc = x->core.end_utc;
    if (!has_a_shift(f->s, e, &fact)) return true;
    shifts_emit(f->out, f->tick, SHIFTS_EVENT_FROZEN, &fact, sizeof fact);
    if (e == NULL) f->free_entries--;
    return room_left(f);
}

void shifts_freeze_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    club_tick_t tick;
    freeze_t f;
    if (slices == NULL || e == NULL || out == NULL || out->ev == NULL) return;
    if (slices[0] == NULL || slices[1] == NULL) return;
    if (!ev_get(e, tick_row(), &tick, sizeof tick)) return;
    if (tick.now_utc <= INT64_MIN + SHIFTS_FREEZE_LOOKBACK_S || tick.now_utc == INT64_MAX) return;
    f.s = slices[0];
    f.cal = slices[1];
    f.tick = e;
    f.out = out;
    f.free_entries = SHIFTS_EVENTS_CAP - (f.s->n_events < SHIFTS_EVENTS_CAP ? f.s->n_events : SHIFTS_EVENTS_CAP);
    shifts_scan(f.cal, tick.now_utc - SHIFTS_FREEZE_LOOKBACK_S, tick.now_utc + 1, freeze_one, &f);
}
