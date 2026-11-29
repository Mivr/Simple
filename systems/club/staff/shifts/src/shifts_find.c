#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

bool shifts_id_is_zero(const uint8_t id[CLUB_ID_BYTES]) {
    return shifts_all_zero(id, CLUB_ID_BYTES);
}

bool shifts_known_event(const cal_entry_t *x) {
    return x != NULL && x->core.brand != 0;
}

uint32_t shifts_entry_at(const shifts_slice_t *s, const uint8_t id[CLUB_ID_BYTES]) {
    uint32_t i;
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        const shifts_entry_t *e = &s->event[i];
        if (e->state != SHIFTS_ENTRY_FREE && memcmp(e->id, id, CLUB_ID_BYTES) == 0) return i;
    }
    return SHIFTS_NOT_FOUND;
}

const shifts_entry_t *shifts_entry_of(const shifts_slice_t *s, const uint8_t id[CLUB_ID_BYTES]) {
    uint32_t at = shifts_entry_at(s, id);
    return at == SHIFTS_NOT_FOUND ? NULL : &s->event[at];
}

uint32_t shifts_free_entry(const shifts_slice_t *s) {
    uint32_t i;
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) {
        if (s->event[i].state == SHIFTS_ENTRY_FREE) return i;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_free_note(const shifts_slice_t *s) {
    uint32_t i;
    for (i = 0; i < SHIFTS_NOTES_CAP; i++) {
        if (s->note[i].position == 0) return i;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_free_series(const shifts_slice_t *s) {
    uint32_t i;
    for (i = 0; i < SHIFTS_SERIES_CAP; i++) {
        if (s->series[i].n_lines == 0) return i;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_series_at(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES]) {
    uint32_t i;
    for (i = 0; i < SHIFTS_SERIES_CAP; i++) {
        const shifts_series_t *x = &s->series[i];
        if (x->n_lines != 0 && memcmp(x->series, series, CLUB_ID_BYTES) == 0) return i;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_note_at(const shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot) {
    uint32_t i;
    for (i = 0; i < SHIFTS_NOTES_CAP; i++) {
        const shifts_note_t *n = &s->note[i];
        if (n->position == position && n->slot == slot && position != 0 &&
            memcmp(n->event, event, CLUB_ID_BYTES) == 0)
            return i;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_row_at(const shifts_entry_t *e, uint8_t position, uint8_t slot) {
    uint32_t i;
    if (e == NULL) return SHIFTS_NOT_FOUND;
    for (i = 0; i < e->n_rows && i < SHIFTS_PER_EVENT; i++) {
        if (e->row[i].position == position && e->row[i].slot == slot) return i;
    }
    return SHIFTS_NOT_FOUND;
}

int32_t shifts_position_pay(const shifts_slice_t *s, uint8_t id) {
    const shifts_position_t *p = shifts_position(s, id);
    return p == NULL ? SHIFTS_NO_PAY : p->pay_cents;
}

const shifts_series_t *shifts_applying(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES], int64_t start_utc) {
    uint32_t at = shifts_series_at(s, series);
    if (at == SHIFTS_NOT_FOUND || start_utc < s->series[at].since_utc) return NULL;
    return &s->series[at];
}

const shifts_line_t *shifts_find_head(const shifts_series_t *d, uint8_t position, uint8_t slot) {
    unsigned seen = 0, i;
    for (i = 0; i < d->n_lines && i < SHIFTS_LINES_CAP; i++) {
        const shifts_line_t *l = &d->line[i];
        if (l->position != position) continue;
        if (slot > seen && slot <= seen + l->count) return l;
        seen += l->count;
    }
    return NULL;
}

static unsigned earlier_heads_of(const shifts_series_t *d, unsigned line, uint8_t position) {
    unsigned seen = 0, i;
    for (i = 0; i < line; i++) {
        if (d->line[i].position == position) seen += d->line[i].count;
    }
    return seen;
}

bool shifts_head_at(const shifts_series_t *d, uint8_t head, shifts_item_t *out) {
    unsigned first = 0, i;
    for (i = 0; i < d->n_lines && i < SHIFTS_LINES_CAP; i++) {
        const shifts_line_t *l = &d->line[i];
        if (head < first + l->count) {
            memset(out, 0, sizeof *out);
            out->position = l->position;
            out->slot = (uint8_t)(1u + earlier_heads_of(d, i, l->position) + (head - first));
            out->start_offset = l->start_offset;
            out->end_offset = l->end_offset;
            return true;
        }
        first += l->count;
    }
    return false;
}
