#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

enum { PEEK = 4, ROUNDS_MAX = SHIFTS_EVENTS_CAP * SHIFTS_PER_EVENT, BITS_PER_BYTE = 8, FIRST_BYTES = 4 };

typedef struct {
    const contracts_source_t *source;
    uint32_t person;
    const contracts_item_t *after;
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

uint32_t contracts_next_person(const shifts_slice_t *shifts, uint32_t after) {
    uint32_t best = 0, entry;
    if (shifts == NULL) return 0;
    for (entry = 0; entry < SHIFTS_EVENTS_CAP; entry++) {
        if (shifts->event[entry].state == SHIFTS_ENTRY_FREE) continue;
        best = smallest_after(&shifts->event[entry], after, best);
    }
    return best;
}

typedef struct {
    int64_t start_utc;
    const uint8_t *event;
    uint8_t position;
    uint8_t slot;
} shift_key_t;

static shift_key_t key_of_seen(const shifts_person_shift_t *seen) {
    shift_key_t key = {seen->shift.start_utc, seen->event.id, seen->shift.position, seen->shift.slot};
    return key;
}

static shift_key_t key_of_item(const contracts_item_t *item) {
    shift_key_t key = {item->start_utc, item->event, item->position, item->slot};
    return key;
}

static bool key_before(shift_key_t left, shift_key_t right) {
    if (left.start_utc != right.start_utc) return left.start_utc < right.start_utc;
    if (left.position != right.position) return left.position < right.position;
    if (left.slot != right.slot) return left.slot < right.slot;
    return memcmp(left.event, right.event, CLUB_ID_BYTES) < 0;
}

static bool seen_before(const shifts_person_shift_t *left, const shifts_person_shift_t *right) {
    return key_before(key_of_seen(left), key_of_seen(right));
}

static bool after_precedes(const contracts_item_t *after, const shifts_person_shift_t *seen) {
    return key_before(key_of_item(after), key_of_seen(seen));
}

static uint32_t first_bytes(const uint8_t *event_id) {
    uint32_t value = 0;
    int index;
    for (index = 0; index < FIRST_BYTES; index++) value |= (uint32_t)event_id[index] << (BITS_PER_BYTE * index);
    return value;
}

static void item_of(const shifts_person_shift_t *seen, contracts_item_t *out) {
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

static bool eligible(const pick_t *pick, const shifts_person_shift_t *seen) {
    if (seen->shift.start_utc < pick->from_utc || seen->shift.start_utc >= pick->to_utc) return false;
    return pick->after == NULL || after_precedes(pick->after, seen);
}

static size_t peek(const pick_t *pick, int64_t low, contracts_item_t *out, bool *found, int64_t *reach) {
    shifts_person_shift_t seen[PEEK];
    const contracts_source_t *source = pick->source;
    size_t count = shifts_of_person(source->shifts, source->cal, pick->person, low, pick->to_utc, seen, PEEK);
    size_t index, best = PEEK;
    *reach = low;
    for (index = 0; index < count && index < PEEK; index++) {
        if (seen[index].shift.end_utc > *reach) *reach = seen[index].shift.end_utc;
        if (!eligible(pick, &seen[index])) continue;
        if (best == PEEK || seen_before(&seen[index], &seen[best])) best = index;
    }
    *found = best < PEEK;
    if (*found) item_of(&seen[best], out);
    return count;
}

bool contracts_next_shift(const contracts_source_t *source, uint32_t person, const contracts_item_t *after,
                          int64_t from_utc, int64_t to_utc, contracts_item_t *out) {
    pick_t pick = {source, person, after, from_utc, to_utc};
    int64_t low = after != NULL && after->start_utc > from_utc ? after->start_utc : from_utc;
    size_t round;
    if (source == NULL || out == NULL || person == 0) return false;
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

bool contracts_item_minutes(const contracts_slice_t *slice, const contracts_item_t *item, contracts_minutes_t *out) {
    const contracts_contract_t *contract = contracts_of(slice, item->person, item->night);
    uint8_t break_minutes = contract == NULL ? 0 : contract->break_minutes;
    return contracts_shift_minutes(item->start_utc, item->end_utc, break_minutes, out);
}

void contracts_row_of_item(const contracts_item_t *item, contracts_row_t *out) {
    memset(out, 0, sizeof *out);
    out->start_utc = item->start_utc;
    out->end_utc = item->end_utc;
    out->person = item->person;
    out->position = item->position;
    out->slot = item->slot;
    out->event_first = item->event_first;
}
