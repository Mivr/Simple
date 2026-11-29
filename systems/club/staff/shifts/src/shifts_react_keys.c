#include <string.h>

#include "systems/club/staff/shifts/src/shifts_command.h"

void shifts_react_unassign(const shifts_cmd_t *c) {
    shifts_key_t k;
    shifts_scope_t sc;
    shifts_item_t it;
    shifts_problem_t pr;
    shifts_row_t row;
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_UNASSIGN), &k, sizeof k)) return;
    pr = shifts_key_problem(c, &k, &sc, &it);
    if (pr.reason != 0) {
        shifts_refuse(c, k.event, &pr);
        return;
    }
    if (it.person == 0) return;
    row = shifts_row_for(&sc, &it);
    row.person = 0;
    shifts_answer_row(c, k.event, &row);
}

static bool leaves_tombstone(const shifts_scope_t *sc, const shifts_item_t *it) {
    return sc->state == SHIFTS_STATE_PLANNED && it->source == SHIFTS_FROM_DEFAULTS;
}

static void bury_default(const shifts_cmd_t *c, const shifts_key_t *k, const shifts_scope_t *sc,
                         const shifts_item_t *it) {
    shifts_problem_t pr = {0, k->position, k->slot, 0};
    shifts_row_t row;
    if (shifts_row_at(sc->entry, k->position, k->slot) == SHIFTS_NOT_FOUND) pr.reason = shifts_room_problem(c, sc);
    if (pr.reason != 0) {
        shifts_refuse(c, k->event, &pr);
        return;
    }
    row = shifts_row_for(sc, it);
    row.flags = (uint8_t)((row.flags & ~SHIFTS_ROW_ADDED) | SHIFTS_ROW_REMOVED);
    row.person = 0;
    shifts_answer_row(c, k->event, &row);
}

void shifts_react_remove(const shifts_cmd_t *c) {
    shifts_key_t k;
    shifts_scope_t sc;
    shifts_item_t it;
    shifts_problem_t pr;
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_REMOVE), &k, sizeof k)) return;
    pr = shifts_key_problem(c, &k, &sc, &it);
    if (pr.reason == 0 && it.person != 0) {
        pr.reason = SHIFTS_REJECT_TAKEN;
        pr.person = it.person;
    }
    if (pr.reason != 0) {
        shifts_refuse(c, k.event, &pr);
    } else if (leaves_tombstone(&sc, &it)) {
        bury_default(c, &k, &sc, &it);
    } else {
        shifts_answer(c, SHIFTS_ROW_DROPPED, &k, sizeof k);
    }
}

static shifts_key_t key_of_note(const shifts_note_t *n) {
    shifts_key_t k;
    memcpy(k.event, n->event, CLUB_ID_BYTES);
    k.position = n->position;
    k.slot = n->slot;
    memcpy(k.reserved, n->reserved, sizeof k.reserved);
    return k;
}

static uint8_t note_store_problem(const shifts_cmd_t *c, const shifts_note_t *n, const shifts_scope_t *sc) {
    if (shifts_note_at(c->s, n->event, n->position, n->slot) == SHIFTS_NOT_FOUND &&
        shifts_free_note(c->s) == SHIFTS_NOT_FOUND)
        return SHIFTS_REJECT_FULL_NOTES;
    if (shifts_row_at(sc->entry, n->position, n->slot) == SHIFTS_NOT_FOUND) return shifts_room_problem(c, sc);
    return 0;
}

static bool note_changes(const shifts_slice_t *s, const shifts_note_t *n) {
    uint32_t at = shifts_note_at(s, n->event, n->position, n->slot);
    if (n->text[0] == 0) return at != SHIFTS_NOT_FOUND;
    return at == SHIFTS_NOT_FOUND || memcmp(s->note[at].text, n->text, sizeof n->text) != 0;
}

static void answer_note(const shifts_cmd_t *c, const shifts_note_t *n, const shifts_scope_t *sc,
                        const shifts_item_t *it) {
    shifts_problem_t pr = {0, n->position, n->slot, 0};
    shifts_row_t row;
    if (n->text[0] != 0) pr.reason = note_store_problem(c, n, sc);
    if (pr.reason != 0) {
        shifts_refuse(c, n->event, &pr);
        return;
    }
    if (shifts_row_at(sc->entry, n->position, n->slot) == SHIFTS_NOT_FOUND) {
        row = shifts_row_for(sc, it);
        shifts_answer_row(c, n->event, &row);
    }
    shifts_answer(c, SHIFTS_NOTE_SET, n, sizeof *n);
}

void shifts_react_note(const shifts_cmd_t *c) {
    shifts_note_t n;
    shifts_key_t k;
    shifts_scope_t sc;
    shifts_item_t it;
    shifts_problem_t pr = {0, 0, 0, 0};
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_PUT_NOTE), &n, sizeof n)) return;
    k = key_of_note(&n);
    if (n.position != 0 && n.slot != 0 && shifts_all_zero(n.reserved, sizeof n.reserved) &&
        !shifts_text_ok(n.text, sizeof n.text)) {
        pr.position = n.position;
        pr.slot = n.slot;
        pr.reason = SHIFTS_REJECT_BAD_TEXT;
    } else {
        pr = shifts_key_problem(c, &k, &sc, &it);
    }
    if (pr.reason != 0) {
        shifts_refuse(c, n.event, &pr);
    } else if (note_changes(c->s, &n)) {
        answer_note(c, &n, &sc, &it);
    }
}
