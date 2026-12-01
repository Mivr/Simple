#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_internal.h"

enum { PEEK = 3, ROUNDS_MAX = SHIFTS_EVENTS_CAP * SHIFTS_PER_EVENT, FIRST_BYTES = 4, BITS_PER_BYTE = 8 };

typedef struct {
    const labourtool_run_t *run;
    uint32_t person;
    const labourtool_shift_t *after;
    int64_t from_utc;
    int64_t to_utc;
} pick_t;

static uint32_t smallest_after(const shifts_entry_t *entry, uint32_t after, uint32_t best) {
    uint32_t row;
    for (row = 0; row < entry->n_rows && row < SHIFTS_PER_EVENT; row++) {
        uint32_t person = entry->row[row].person;
        if (person > after && (best == 0 || person < best)) best = person;
    }
    return best;
}

uint32_t labourtool_next_person(const shifts_slice_t *shifts, uint32_t after) {
    uint32_t best = 0, entry;
    if (shifts == NULL) return 0;
    for (entry = 0; entry < SHIFTS_EVENTS_CAP; entry++) {
        if (shifts->event[entry].state == SHIFTS_ENTRY_FREE) continue;
        best = smallest_after(&shifts->event[entry], after, best);
    }
    return best;
}

static bool declared_in(const contracts_contract_t *contract, const labourtool_range_t *range) {
    if (contract->kind < CONTRACTS_PART_TIME || contract->kind > CONTRACTS_OWNER) return false;
    if (contract->start_day > range->to_day) return false;
    return contract->end_day == 0 || contract->end_day >= range->from_day;
}

uint32_t labourtool_next_declared(const labourtool_run_t *run, uint32_t after, const labourtool_range_t *range) {
    uint32_t best = 0, index;
    for (index = 0; index < run->contracts->n_contracts && index < CONTRACTS_CAP; index++) {
        const contracts_contract_t *contract = &run->contracts->contracts[index];
        if (!declared_in(contract, range) || contract->person <= after) continue;
        if (best == 0 || contract->person < best) best = contract->person;
    }
    return best;
}

const contracts_contract_t *labourtool_contract_in(const labourtool_run_t *run, uint32_t person,
                                                   const labourtool_range_t *range) {
    const contracts_contract_t *found = NULL;
    uint32_t index;
    for (index = 0; index < run->contracts->n_contracts && index < CONTRACTS_CAP; index++) {
        const contracts_contract_t *contract = &run->contracts->contracts[index];
        if (contract->person != person || !declared_in(contract, range)) continue;
        if (found == NULL || contract->start_day > found->start_day) found = contract;
    }
    return found;
}

static bool key_before(const labourtool_shift_t *left, const labourtool_shift_t *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return memcmp(left->event, right->event, CLUB_ID_BYTES) < 0;
}

static uint32_t first_bytes(const uint8_t *event_id) {
    uint32_t value = 0;
    int index;
    for (index = 0; index < FIRST_BYTES; index++) value |= (uint32_t)event_id[index] << (BITS_PER_BYTE * index);
    return value;
}

static void shift_of(const shifts_person_shift_t *seen, labourtool_shift_t *out) {
    memset(out, 0, sizeof *out);
    out->start_utc = seen->shift.start_utc;
    out->end_utc = seen->shift.end_utc;
    out->person = seen->shift.person;
    out->position = seen->shift.position;
    out->slot = seen->shift.slot;
    out->flags = seen->shift.flags;
    out->night = eutime_night(seen->event.start_utc, CLUB_UTC_OFFSET_S);
    memcpy(out->event, seen->event.id, CLUB_ID_BYTES);
    out->event_first = first_bytes(seen->event.id);
}

static bool eligible(const pick_t *pick, const labourtool_shift_t *seen) {
    if (seen->start_utc < pick->from_utc || seen->start_utc >= pick->to_utc) return false;
    return pick->after == NULL || key_before(pick->after, seen);
}

static size_t peek(const pick_t *pick, int64_t low, labourtool_shift_t *out, bool *found, int64_t *reach) {
    shifts_person_shift_t seen[PEEK];
    labourtool_shift_t candidate;
    size_t count = shifts_of_person(pick->run->shifts, pick->run->cal, pick->person, low, pick->to_utc, seen, PEEK);
    size_t index;
    *reach = low;
    *found = false;
    for (index = 0; index < count && index < PEEK; index++) {
        if (seen[index].shift.end_utc > *reach) *reach = seen[index].shift.end_utc;
        shift_of(&seen[index], &candidate);
        if (!eligible(pick, &candidate) || (*found && !key_before(&candidate, out))) continue;
        *out = candidate;
        *found = true;
    }
    return count;
}

bool labourtool_next_shift(const labourtool_run_t *run, uint32_t person, const labourtool_shift_t *after,
                           int64_t from_utc, int64_t to_utc, labourtool_shift_t *out) {
    pick_t pick = {run, person, after, from_utc, to_utc};
    int64_t low = after != NULL && after->start_utc > from_utc ? after->start_utc : from_utc;
    size_t round;
    if (run->shifts == NULL || run->cal == NULL || person == 0) return false;
    for (round = 0; round < ROUNDS_MAX && low < to_utc; round++) {
        bool found = false;
        int64_t reach = low;
        size_t count = peek(&pick, low, out, &found, &reach);
        if (found) return true;
        if (count <= PEEK || reach <= low) return false;
        low = reach;
    }
    return false;
}

bool labourtool_shift_minutes(const labourtool_run_t *run, const labourtool_shift_t *shift,
                              contracts_minutes_t *out) {
    const contracts_contract_t *contract = contracts_of(run->contracts, shift->person, shift->night);
    uint8_t break_minutes = contract == NULL ? 0 : contract->break_minutes;
    return contracts_shift_minutes(shift->start_utc, shift->end_utc, break_minutes, out);
}

int64_t labourtool_night_start(int32_t night) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
}
