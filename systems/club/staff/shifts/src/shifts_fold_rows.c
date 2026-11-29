#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

static uint32_t claim_entry(shifts_slice_t *s, const uint8_t id[CLUB_ID_BYTES]) {
    uint32_t at = shifts_free_entry(s);
    if (at == SHIFTS_NOT_FOUND) return at;
    memset(&s->event[at], 0, sizeof s->event[at]);
    memcpy(s->event[at].id, id, CLUB_ID_BYTES);
    s->event[at].state = SHIFTS_ENTRY_OPEN;
    shifts_count_up(&s->n_events);
    return at;
}

static uint32_t entry_or_claim(shifts_slice_t *s, const uint8_t id[CLUB_ID_BYTES]) {
    uint32_t at = shifts_entry_at(s, id);
    return at != SHIFTS_NOT_FOUND ? at : claim_entry(s, id);
}

static bool put_row(shifts_entry_t *e, const shifts_row_t *row) {
    uint32_t r = shifts_row_at(e, row->position, row->slot);
    if (r == SHIFTS_NOT_FOUND) {
        if (e->n_rows >= SHIFTS_PER_EVENT) return false;
        r = e->n_rows++;
    }
    e->row[r] = *row;
    return true;
}

void shifts_fold_row_set(shifts_slice_t *s, const ev_t *e) {
    shifts_row_set_t rs;
    uint32_t at;
    if (!ev_get(e, shifts_row_of(SHIFTS_ROW_SET), &rs, sizeof rs)) return;
    at = rs.row.position == 0 || rs.row.slot == 0 ? SHIFTS_NOT_FOUND : entry_or_claim(s, rs.event);
    if (at == SHIFTS_NOT_FOUND || !put_row(&s->event[at], &rs.row)) {
        shifts_count_unapplied(s);
        return;
    }
    if ((rs.row.flags & SHIFTS_ROW_REMOVED) != 0) shifts_drop_note(s, rs.event, rs.row.position, rs.row.slot);
}

static void free_entry(shifts_slice_t *s, uint32_t at) {
    shifts_drop_stale_notes(s, at);
    memset(&s->event[at], 0, sizeof s->event[at]);
    shifts_count_down(&s->n_events);
}

static void take_row_out(shifts_entry_t *e, uint32_t r) {
    uint32_t i;
    for (i = r; i + 1u < e->n_rows; i++) e->row[i] = e->row[i + 1u];
    e->n_rows--;
    memset(&e->row[e->n_rows], 0, sizeof e->row[0]);
}

void shifts_fold_row_dropped(shifts_slice_t *s, const ev_t *e) {
    shifts_key_t k;
    uint32_t at, r;
    if (!ev_get(e, shifts_row_of(SHIFTS_ROW_DROPPED), &k, sizeof k)) return;
    at = shifts_entry_at(s, k.event);
    if (at == SHIFTS_NOT_FOUND) return;
    r = shifts_row_at(&s->event[at], k.position, k.slot);
    if (r == SHIFTS_NOT_FOUND) return;
    take_row_out(&s->event[at], r);
    shifts_drop_note(s, k.event, k.position, k.slot);
    if (s->event[at].state == SHIFTS_ENTRY_OPEN && s->event[at].n_rows == 0) free_entry(s, at);
}

static shifts_row_t frozen_row(const shifts_item_t *it) {
    shifts_row_t row;
    memset(&row, 0, sizeof row);
    row.position = it->position;
    row.slot = it->slot;
    row.flags = (uint8_t)(SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED | (it->flags & SHIFTS_ROW_ADDED));
    row.person = it->person;
    row.start_offset = it->start_offset;
    row.end_offset = it->end_offset;
    row.pay_cents = it->pay_cents;
    return row;
}

static uint16_t heads_without_row(const shifts_scope_t *sc) {
    shifts_item_t it;
    uint16_t open = 0;
    uint8_t h;
    for (h = 0; sc->defaults != NULL && h < sc->defaults->n_heads; h++) {
        if (!shifts_head_at(sc->defaults, h, &it)) break;
        if (shifts_row_at(sc->entry, it.position, it.slot) == SHIFTS_NOT_FOUND) open = (uint16_t)(open | (1u << h));
    }
    return open;
}

static uint8_t keep_shown_rows(const shifts_scope_t *sc, shifts_entry_t *e) {
    shifts_item_t it;
    uint8_t kept = 0, r;
    for (r = 0; r < e->n_rows && r < SHIFTS_PER_EVENT; r++) {
        if (shifts_classify(sc, &e->row[r], &it)) e->row[kept++] = frozen_row(&it);
    }
    return kept;
}

static uint8_t add_open_heads(const shifts_scope_t *sc, shifts_entry_t *e, uint16_t open, uint8_t n) {
    shifts_item_t it;
    uint8_t h;
    for (h = 0; sc->defaults != NULL && h < sc->defaults->n_heads && n < SHIFTS_PER_EVENT; h++) {
        if ((open & (1u << h)) == 0 || !shifts_head_at(sc->defaults, h, &it)) continue;
        it.pay_cents = shifts_position_pay(sc->s, it.position);
        e->row[n++] = frozen_row(&it);
    }
    return n;
}

static bool row_before(const shifts_row_t *a, const shifts_row_t *b) {
    if (a->position != b->position) return a->position < b->position;
    return a->slot < b->slot;
}

static void sort_rows(shifts_entry_t *e) {
    uint8_t i, j;
    for (i = 1; i < e->n_rows && i < SHIFTS_PER_EVENT; i++) {
        shifts_row_t x = e->row[i];
        for (j = i; j > 0 && row_before(&x, &e->row[j - 1]); j--) e->row[j] = e->row[j - 1];
        e->row[j] = x;
    }
}

static void freeze_entry(shifts_slice_t *s, uint32_t at, const shifts_frozen_t *f) {
    shifts_entry_t *e = &s->event[at];
    shifts_scope_t sc;
    uint16_t open;
    uint8_t n;
    memset(&sc, 0, sizeof sc);
    sc.s = s;
    sc.entry = e;
    sc.defaults = shifts_applying(s, f->series, f->start_utc);
    sc.state = SHIFTS_STATE_PLANNED;
    open = heads_without_row(&sc);
    n = keep_shown_rows(&sc, e);
    if (n < SHIFTS_PER_EVENT) memset(&e->row[n], 0, sizeof e->row[0] * (size_t)(SHIFTS_PER_EVENT - n));
    e->n_rows = add_open_heads(&sc, e, open, n);
    sort_rows(e);
    e->start_utc = f->start_utc;
    e->end_utc = f->end_utc;
    e->state = SHIFTS_ENTRY_FROZEN;
    shifts_drop_stale_notes(s, at);
}

void shifts_fold_frozen(shifts_slice_t *s, const ev_t *e) {
    shifts_frozen_t f;
    uint32_t at;
    if (!ev_get(e, shifts_row_of(SHIFTS_EVENT_FROZEN), &f, sizeof f)) return;
    at = shifts_entry_at(s, f.event);
    if (at != SHIFTS_NOT_FOUND && s->event[at].state == SHIFTS_ENTRY_FROZEN) return;
    if (at == SHIFTS_NOT_FOUND) at = claim_entry(s, f.event);
    if (at == SHIFTS_NOT_FOUND) {
        shifts_count_unapplied(s);
        return;
    }
    freeze_entry(s, at, &f);
}
