#include <string.h>

#include "systems/club/staff/shifts/src/shifts_internal.h"

const shifts_position_t *shifts_position(const shifts_slice_t *s, uint8_t id) {
    if (s == NULL || id == 0 || id > SHIFTS_POSITIONS_CAP) return NULL;
    return s->position[id - 1u].id == id ? &s->position[id - 1u] : NULL;
}

uint8_t shifts_position_by_name(const shifts_slice_t *s, core_str_t name) {
    uint8_t id;
    if (s == NULL || name.ptr == NULL) return 0;
    for (id = 1; id <= SHIFTS_POSITIONS_CAP; id++) {
        const shifts_position_t *p = shifts_position(s, id);
        if (p != NULL && shifts_same_name(p->name, shifts_text_len(p->name, sizeof p->name), name.ptr, name.len))
            return id;
    }
    return 0;
}

const shifts_series_t *shifts_defaults(const shifts_slice_t *s, const uint8_t series[CLUB_ID_BYTES]) {
    uint32_t at;
    if (s == NULL || series == NULL) return NULL;
    at = shifts_series_at(s, series);
    return at == SHIFTS_NOT_FOUND ? NULL : &s->series[at];
}

static bool series_before(const shifts_series_t *a, const shifts_series_t *b) {
    if (a->since_utc != b->since_utc) return a->since_utc < b->since_utc;
    return memcmp(a->series, b->series, CLUB_ID_BYTES) < 0;
}

static void insert_series(const shifts_series_t *x, const shifts_series_t **out, size_t n, size_t cap) {
    size_t at = n < cap ? n : cap;
    while (at > 0 && series_before(x, out[at - 1])) {
        if (at < cap) out[at] = out[at - 1];
        at--;
    }
    if (at < cap) out[at] = x;
}

size_t shifts_default_series(const shifts_slice_t *s, const shifts_series_t **out, size_t cap) {
    size_t n = 0, i;
    if (s == NULL || (out == NULL && cap != 0)) return 0;
    for (i = 0; i < SHIFTS_SERIES_CAP; i++) {
        if (s->series[i].n_lines == 0) continue;
        if (cap != 0) insert_series(&s->series[i], out, n, cap);
        n++;
    }
    return n;
}

bool shifts_store_full(const shifts_slice_t *s) {
    return s != NULL && s->n_events == SHIFTS_EVENTS_CAP;
}

core_str_t shifts_note(const shifts_slice_t *s, const uint8_t event[CLUB_ID_BYTES], uint8_t position, uint8_t slot) {
    core_str_t none = {NULL, 0};
    uint32_t at;
    if (s == NULL || event == NULL) return none;
    at = shifts_note_at(s, event, position, slot);
    if (at == SHIFTS_NOT_FOUND) return none;
    none.ptr = s->note[at].text;
    none.len = shifts_text_len(s->note[at].text, sizeof s->note[at].text);
    return none;
}
