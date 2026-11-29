#include <string.h>

#include "systems/club/staff/shifts/src/shifts_command.h"

bool shifts_find_shift(const shifts_scope_t *sc, uint8_t position, uint8_t slot, shifts_item_t *out) {
    shifts_walk_t w;
    shifts_walk_start(&w, sc);
    while (shifts_walk_next(&w, out)) {
        if (out->position == position && out->slot == slot) return true;
    }
    return false;
}

size_t shifts_count_shifts(const shifts_scope_t *sc) {
    shifts_walk_t w;
    shifts_item_t it;
    size_t n = 0;
    shifts_walk_start(&w, sc);
    while (shifts_walk_next(&w, &it)) n++;
    return n;
}

bool shifts_other_holder(const shifts_scope_t *sc, uint32_t person, uint8_t position, uint8_t slot,
                         shifts_item_t *out) {
    shifts_walk_t w;
    shifts_walk_start(&w, sc);
    while (shifts_walk_next(&w, out)) {
        if (out->person == person && (out->position != position || out->slot != slot)) return true;
    }
    return false;
}

unsigned shifts_top_slot(const shifts_scope_t *sc, uint8_t position) {
    shifts_walk_t w;
    shifts_item_t it;
    unsigned top = 0, i;
    shifts_walk_start(&w, sc);
    while (shifts_walk_next(&w, &it)) {
        if (it.position == position && it.slot > top) top = it.slot;
    }
    for (i = 0; sc->entry != NULL && i < sc->entry->n_rows && i < SHIFTS_PER_EVENT; i++) {
        if (sc->entry->row[i].position == position && sc->entry->row[i].slot > top) top = sc->entry->row[i].slot;
    }
    return top;
}

bool shifts_takes_work(const shifts_scope_t *sc) {
    return sc->state == SHIFTS_STATE_PLANNED || sc->state == SHIFTS_STATE_STARTED;
}

uint8_t shifts_room_problem(const shifts_cmd_t *c, const shifts_scope_t *sc) {
    if (sc->entry == NULL && shifts_free_entry(c->s) == SHIFTS_NOT_FOUND) return SHIFTS_REJECT_FULL_EVENTS;
    if (sc->entry != NULL && sc->entry->n_rows >= SHIFTS_PER_EVENT) return SHIFTS_REJECT_FULL_EVENT;
    return 0;
}

shifts_row_t shifts_row_for(const shifts_scope_t *sc, const shifts_item_t *it) {
    shifts_row_t row;
    uint32_t at = shifts_row_at(sc->entry, it->position, it->slot);
    if (at != SHIFTS_NOT_FOUND) return sc->entry->row[at];
    memset(&row, 0, sizeof row);
    row.position = it->position;
    row.slot = it->slot;
    row.start_offset = it->start_offset;
    row.end_offset = it->end_offset;
    row.pay_cents = SHIFTS_NO_PAY;
    return row;
}

void shifts_answer_row(const shifts_cmd_t *c, const uint8_t event[CLUB_ID_BYTES], const shifts_row_t *row) {
    shifts_row_set_t rs;
    memcpy(rs.event, event, CLUB_ID_BYTES);
    rs.row = *row;
    shifts_answer(c, SHIFTS_ROW_SET, &rs, sizeof rs);
}

static bool key_malformed(const shifts_key_t *k) {
    return k->position == 0 || k->slot == 0 || !shifts_all_zero(k->reserved, sizeof k->reserved);
}

shifts_problem_t shifts_key_problem(const shifts_cmd_t *c, const shifts_key_t *k, shifts_scope_t *sc,
                                    shifts_item_t *it) {
    shifts_problem_t pr = {0, k->position, k->slot, 0};
    if (key_malformed(k)) {
        pr.reason = SHIFTS_REJECT_MALFORMED;
    } else if (!shifts_scope_for(c->s, c->cal, k->event, sc)) {
        pr.reason = SHIFTS_REJECT_NO_EVENT;
    } else if (!shifts_find_shift(sc, k->position, k->slot, it)) {
        pr.reason = SHIFTS_REJECT_NO_SHIFT;
    }
    return pr;
}
