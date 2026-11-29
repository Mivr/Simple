#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

void shifts_count_up(uint32_t *n) {
    if (*n < UINT32_MAX) (*n)++;
}

void shifts_count_down(uint32_t *n) {
    if (*n > 0) (*n)--;
}

void shifts_count_unapplied(shifts_slice_t *s) {
    shifts_count_up(&s->n_unapplied);
}

void shifts_drop_note(shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot) {
    uint32_t at = shifts_note_at(s, event, position, slot);
    if (at == SHIFTS_NOT_FOUND) return;
    memset(&s->note[at], 0, sizeof s->note[at]);
    shifts_count_down(&s->n_notes);
}

void shifts_drop_stale_notes(shifts_slice_t *s, uint32_t at) {
    const shifts_entry_t *e = &s->event[at];
    uint32_t i;
    for (i = 0; i < SHIFTS_NOTES_CAP; i++) {
        shifts_note_t *n = &s->note[i];
        if (n->position == 0 || memcmp(n->event, e->id, CLUB_ID_BYTES) != 0) continue;
        if (shifts_row_at(e, n->position, n->slot) != SHIFTS_NOT_FOUND) continue;
        memset(n, 0, sizeof *n);
        shifts_count_down(&s->n_notes);
    }
}

static void fold_position(shifts_slice_t *s, const ev_t *e) {
    shifts_position_t p;
    if (!ev_get(e, shifts_row_of(SHIFTS_POSITION_SET), &p, sizeof p)) return;
    if (p.id == 0 || p.id > SHIFTS_POSITIONS_CAP) {
        shifts_count_unapplied(s);
        return;
    }
    s->position[p.id - 1u] = p;
}

static bool stage_fits(const shifts_stage_t *st) {
    if (st->n == 0 || st->n > SHIFTS_STAGE_LINES) return false;
    if (st->total == 0 || st->total > SHIFTS_LINES_CAP) return false;
    return st->first + st->n <= st->total;
}

void shifts_stage_into(shifts_staging_t *g, const shifts_stage_t *st) {
    unsigned i;
    if (st->first == 0 || memcmp(g->series, st->series, CLUB_ID_BYTES) != 0 || g->total != st->total) {
        memset(g, 0, sizeof *g);
        memcpy(g->series, st->series, CLUB_ID_BYTES);
        g->total = st->total;
    }
    for (i = 0; i < st->n; i++) {
        g->line[st->first + i] = st->line[i];
        g->have = (uint16_t)(g->have | (1u << (st->first + i)));
    }
}

static void fold_staged(shifts_slice_t *s, const ev_t *e) {
    shifts_stage_t st;
    if (!ev_get(e, shifts_row_of(SHIFTS_DEFAULTS_STAGED), &st, sizeof st)) return;
    if (!stage_fits(&st)) {
        shifts_count_unapplied(s);
        return;
    }
    shifts_stage_into(&s->staging, &st);
}

static void fold_note(shifts_slice_t *s, const ev_t *e) {
    shifts_note_t n;
    uint32_t at;
    if (!ev_get(e, shifts_row_of(SHIFTS_NOTE_SET), &n, sizeof n)) return;
    if (n.position == 0) {
        shifts_count_unapplied(s);
        return;
    }
    if (n.text[0] == 0) {
        shifts_drop_note(s, n.event, n.position, n.slot);
        return;
    }
    at = shifts_note_at(s, n.event, n.position, n.slot);
    if (at == SHIFTS_NOT_FOUND) at = shifts_free_note(s);
    if (at == SHIFTS_NOT_FOUND) {
        shifts_count_unapplied(s);
        return;
    }
    if (s->note[at].position == 0) shifts_count_up(&s->n_notes);
    s->note[at] = n;
}

static void fold_rejected(shifts_slice_t *s, const ev_t *e) {
    shifts_rejected_t r;
    if (ev_get(e, shifts_row_of(SHIFTS_REJECTED), &r, sizeof r)) shifts_count_up(&s->n_rejected);
}

void shifts_fold(void *slice, const ev_t *e) {
    shifts_slice_t *s = slice;
    if (s == NULL || e == NULL) return;
    switch (e->h.type) {
    case SHIFTS_POSITION_SET: fold_position(s, e); break;
    case SHIFTS_DEFAULTS_STAGED: fold_staged(s, e); break;
    case SHIFTS_DEFAULTS_SET: shifts_fold_defaults(s, e); break;
    case SHIFTS_ROW_SET: shifts_fold_row_set(s, e); break;
    case SHIFTS_ROW_DROPPED: shifts_fold_row_dropped(s, e); break;
    case SHIFTS_NOTE_SET: fold_note(s, e); break;
    case SHIFTS_EVENT_FROZEN: shifts_fold_frozen(s, e); break;
    case SHIFTS_REJECTED: fold_rejected(s, e); break;
    default: break;
    }
}
