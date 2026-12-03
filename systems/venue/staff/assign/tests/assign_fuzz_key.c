#include <string.h>

#include "systems/venue/staff/assign/tests/assign_fuzz_world.h"

static uint8_t key_reason(const fuzz_world *held, const staff_shift_key *key, const shifts_shift **shift) {
    static const uint8_t zero[6];
    if (key->position == 0 || key->slot == 0 || memcmp(key->reserved, zero, sizeof zero) != 0) {
        return STAFF_SHIFT_REASON_MALFORMED;
    }
    if (!held->known) return STAFF_SHIFT_REASON_NO_EVENT;
    *shift = fuzz_shown_at(held, key->position, key->slot);
    return *shift == NULL ? STAFF_SHIFT_REASON_NO_SHIFT : 0;
}

static void put_row(fuzz_expect *expect, const uint8_t event[STAFF_ID_BYTES], const shifts_row *row) {
    expect->row_emitted = true;
    memcpy(expect->row.event, event, STAFF_ID_BYTES);
    expect->row.position = row->position;
    expect->row.slot = row->slot;
    expect->row.flags = row->flags;
    expect->row.person = row->person;
    expect->row.start_offset = row->start_offset;
    expect->row.end_offset = row->end_offset;
    expect->row.pay_cents = row->pay_cents;
}

static bool tombstones(const fuzz_world *held, const shifts_shift *shift) {
    return held->event.state == SHIFTS_STATE_PLANNED && shift->source == SHIFTS_FROM_DEFAULTS;
}

static shifts_row buried(const fuzz_world *held, const shifts_shift *shift) {
    shifts_row row = fuzz_base_row(held, shift);
    row.flags = (uint8_t)((row.flags & ~STAFF_ROW_ADDED) | STAFF_ROW_REMOVED);
    row.person = 0;
    return row;
}

static uint8_t remove_reason(const fuzz_world *held, const shifts_shift *shift, fuzz_expect *expect) {
    shifts_row row = buried(held, shift);
    if (shift->person != 0) {
        expect->person = shift->person;
        return STAFF_SHIFT_REASON_TAKEN;
    }
    if (tombstones(held, shift) && fuzz_row_at(held, shift->position, shift->slot) == NULL && fuzz_room_reason(held) != 0) {
        return fuzz_room_reason(held);
    }
    if (tombstones(held, shift)) return fuzz_row_fits(&row) ? 0 : STAFF_SHIFT_REASON_MALFORMED;
    return shift->position >= 1 && shift->position <= 32 && shift->slot >= 1 ? 0 : STAFF_SHIFT_REASON_MALFORMED;
}

static void remove_result(const fuzz_world *held, const staff_shift_key *key, const shifts_shift *shift,
                          fuzz_expect *expect) {
    shifts_row row = buried(held, shift);
    expect->outcome = STAFF_OUTCOME_CHANGED;
    if (tombstones(held, shift)) {
        put_row(expect, key->event, &row);
    } else {
        expect->dropped = true;
    }
}

static uint8_t unassign_reason(const fuzz_world *held, const shifts_shift *shift) {
    shifts_row row = fuzz_base_row(held, shift);
    row.person = 0;
    return shift->person != 0 && !fuzz_row_fits(&row) ? STAFF_SHIFT_REASON_MALFORMED : 0;
}

static void unassign_result(const fuzz_world *held, const staff_shift_key *key, const shifts_shift *shift,
                            fuzz_expect *expect) {
    shifts_row row = fuzz_base_row(held, shift);
    expect->outcome = STAFF_OUTCOME_UNCHANGED;
    if (shift->person == 0) return;
    expect->outcome = STAFF_OUTCOME_CHANGED;
    expect->person = shift->person;
    row.person = 0;
    put_row(expect, key->event, &row);
}

fuzz_expect fuzz_model_key(const shifts_roster *before, const staff_shift_key *key, bool removing) {
    fuzz_expect expect = {.answers = true, .position = key->position, .slot = key->slot};
    const fuzz_world *held = fuzz_world_load(before, key->event);
    const shifts_shift *shift = NULL;
    uint8_t reason = key_reason(held, key, &shift);
    if (reason == 0 && removing) reason = remove_reason(held, shift, &expect);
    if (reason == 0 && !removing) reason = unassign_reason(held, shift);
    if (reason != 0) {
        expect.reason = reason;
        expect.outcome = STAFF_OUTCOME_REFUSED;
        return expect;
    }
    if (removing) remove_result(held, key, shift, &expect);
    else unassign_result(held, key, shift, &expect);
    return expect;
}
