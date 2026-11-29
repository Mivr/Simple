#include <string.h>

#include "systems/club/staff/shifts/src/shifts_command.h"

static bool put_malformed(const shifts_put_t *p, bool adding) {
    if (p->reserved != 0 || p->position == 0 || (p->fix & ~SHIFTS_FIX_KNOWN) != 0) return true;
    if ((p->fix & SHIFTS_FIX_TIMES) == 0 && (p->start_offset != 0 || p->end_offset != 0)) return true;
    if ((p->fix & SHIFTS_FIX_PAY) == 0 && p->pay_cents != 0) return true;
    return adding ? p->slot != 0 : p->slot == 0 || p->person == 0;
}

static uint8_t fixed_problem(const shifts_scope_t *sc, const shifts_put_t *p) {
    if ((p->fix & SHIFTS_FIX_TIMES) != 0) {
        int64_t start = sc->start_utc + 60 * (int64_t)p->start_offset;
        int64_t end = sc->end_utc + 60 * (int64_t)p->end_offset;
        if (!shifts_offset_ok(p->start_offset) || !shifts_offset_ok(p->end_offset) || end <= start)
            return SHIFTS_REJECT_BAD_TIME;
    }
    if ((p->fix & SHIFTS_FIX_PAY) != 0 && !shifts_pay_ok(p->pay_cents)) return SHIFTS_REJECT_BAD_PAY;
    return 0;
}

static void apply_fixed(shifts_row_t *row, const shifts_put_t *p) {
    if ((p->fix & SHIFTS_FIX_TIMES) != 0) {
        row->start_offset = p->start_offset;
        row->end_offset = p->end_offset;
        row->flags = (uint8_t)(row->flags | SHIFTS_ROW_TIMES_FIXED);
    }
    if ((p->fix & SHIFTS_FIX_PAY) != 0) {
        row->pay_cents = p->pay_cents;
        row->flags = (uint8_t)(row->flags | SHIFTS_ROW_PAY_FIXED);
    }
}

static shifts_problem_t put_event_problem(const shifts_cmd_t *c, const shifts_put_t *p, shifts_scope_t *sc,
                                          bool adding) {
    shifts_problem_t pr = {0, p->position, p->slot, p->person};
    if (put_malformed(p, adding)) {
        pr.reason = SHIFTS_REJECT_MALFORMED;
    } else if (!shifts_scope_for(c->s, c->cal, p->event, sc) || !shifts_takes_work(sc)) {
        pr.reason = SHIFTS_REJECT_NO_EVENT;
    } else if (shifts_position(c->s, p->position) == NULL) {
        pr.reason = SHIFTS_REJECT_NO_POSITION;
    } else if (p->person != 0 && !people_active(c->people, p->person)) {
        pr.reason = SHIFTS_REJECT_NO_PERSON;
    }
    return pr;
}

static shifts_problem_t twice_problem(const shifts_scope_t *sc, const shifts_put_t *p) {
    shifts_problem_t pr = {0, p->position, p->slot, p->person};
    shifts_item_t holder;
    if (p->person != 0 && shifts_other_holder(sc, p->person, p->position, p->slot, &holder)) {
        pr.reason = SHIFTS_REJECT_TWICE;
        pr.position = holder.position;
        pr.slot = holder.slot;
    }
    return pr;
}

static shifts_problem_t assign_shift_problem(const shifts_cmd_t *c, const shifts_put_t *p, const shifts_scope_t *sc,
                                             shifts_item_t *it) {
    shifts_problem_t pr = {0, p->position, p->slot, p->person};
    if (!shifts_find_shift(sc, p->position, p->slot, it)) {
        pr.reason = SHIFTS_REJECT_NO_SHIFT;
    } else if (it->person != 0 && it->person != p->person) {
        pr.reason = SHIFTS_REJECT_TAKEN;
        pr.person = it->person;
    } else {
        pr = twice_problem(sc, p);
    }
    if (pr.reason == 0) pr.reason = fixed_problem(sc, p);
    if (pr.reason == 0 && shifts_row_at(sc->entry, p->position, p->slot) == SHIFTS_NOT_FOUND)
        pr.reason = shifts_room_problem(c, sc);
    return pr;
}

void shifts_react_assign(const shifts_cmd_t *c) {
    shifts_put_t p;
    shifts_scope_t sc;
    shifts_item_t it;
    shifts_problem_t pr;
    shifts_row_t row;
    uint32_t at;
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_ASSIGN), &p, sizeof p)) return;
    pr = put_event_problem(c, &p, &sc, false);
    if (pr.reason == 0) pr = assign_shift_problem(c, &p, &sc, &it);
    if (pr.reason != 0) {
        shifts_refuse(c, p.event, &pr);
        return;
    }
    row = shifts_row_for(&sc, &it);
    row.person = p.person;
    apply_fixed(&row, &p);
    at = shifts_row_at(sc.entry, p.position, p.slot);
    if (at != SHIFTS_NOT_FOUND && memcmp(&row, &sc.entry->row[at], sizeof row) == 0) return;
    shifts_answer_row(c, p.event, &row);
}

static uint8_t add_room_problem(const shifts_cmd_t *c, const shifts_put_t *p, const shifts_scope_t *sc) {
    if (shifts_count_shifts(sc) >= SHIFTS_PER_EVENT) return SHIFTS_REJECT_FULL_EVENT;
    if (sc->entry != NULL && sc->entry->n_rows >= SHIFTS_PER_EVENT) return SHIFTS_REJECT_FULL_EVENT;
    if (sc->entry == NULL && shifts_free_entry(c->s) == SHIFTS_NOT_FOUND) return SHIFTS_REJECT_FULL_EVENTS;
    if (shifts_top_slot(sc, p->position) >= SHIFTS_SLOT_MAX) return SHIFTS_REJECT_FULL_EVENT;
    return 0;
}

static shifts_problem_t add_problem(const shifts_cmd_t *c, const shifts_put_t *p, shifts_scope_t *sc) {
    shifts_problem_t pr = put_event_problem(c, p, sc, true);
    if (pr.reason == 0) pr = twice_problem(sc, p);
    if (pr.reason == 0) pr.reason = fixed_problem(sc, p);
    if (pr.reason == 0) pr.reason = add_room_problem(c, p, sc);
    return pr;
}

static void first_default_offsets(const shifts_scope_t *sc, uint8_t position, shifts_row_t *row) {
    unsigned i;
    for (i = 0; sc->defaults != NULL && i < sc->defaults->n_lines && i < SHIFTS_LINES_CAP; i++) {
        if (sc->defaults->line[i].position != position) continue;
        row->start_offset = sc->defaults->line[i].start_offset;
        row->end_offset = sc->defaults->line[i].end_offset;
        return;
    }
}

void shifts_react_add(const shifts_cmd_t *c) {
    shifts_put_t p;
    shifts_scope_t sc;
    shifts_problem_t pr;
    shifts_row_t row;
    if (!ev_get(c->cmd, shifts_row_of(SHIFTS_ADD), &p, sizeof p)) return;
    pr = add_problem(c, &p, &sc);
    if (pr.reason != 0) {
        shifts_refuse(c, p.event, &pr);
        return;
    }
    memset(&row, 0, sizeof row);
    row.position = p.position;
    row.slot = (uint8_t)(shifts_top_slot(&sc, p.position) + 1u);
    row.flags = SHIFTS_ROW_ADDED;
    row.person = p.person;
    row.pay_cents = SHIFTS_NO_PAY;
    first_default_offsets(&sc, p.position, &row);
    apply_fixed(&row, &p);
    shifts_answer_row(c, p.event, &row);
}
