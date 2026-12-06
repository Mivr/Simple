#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

enum { PEEK = 4, ROUNDS_MAX = SHIFTS_EVENTS_CAP * SHIFTS_PER_EVENT, BITS_PER_BYTE = 8, FIRST_BYTES = 4 };

typedef struct peek_run {
    const contracts_pick *pick;
    const contracts_item *after;
    contracts_item *result;
    int64_t low;
    int64_t reach;
    bool found;
} peek_run;

typedef struct shift_key {
    int64_t start_utc;
    const uint8_t *event;
    uint8_t position;
    uint8_t slot;
} shift_key;

uint32_t contracts_next_person(const shifts_roster *roster, uint32_t after) {
    uint32_t best = 0;
    for (uint32_t entry = 0; entry < SHIFTS_EVENTS_CAP; entry++) {
        const shifts_entry *held = &roster->event[entry];
        if (held->state == SHIFTS_ENTRY_FREE) continue;
        for (uint32_t row = 0; row < held->n_rows && row < SHIFTS_PER_EVENT; row++) {
            uint32_t person = held->row[row].person;
            if (person > after && (best == 0 || person < best)) best = person;
        }
    }
    return best;
}

static shift_key key_of_seen(const shifts_person_shift *seen) {
    shift_key key = {seen->shift.start_utc, seen->event.identity, seen->shift.position, seen->shift.slot};
    return key;
}

static shift_key key_of_item(const contracts_item *item) {
    shift_key key = {item->start_utc, item->event, item->position, item->slot};
    return key;
}

static bool key_before(shift_key left, shift_key right) {
    if (left.start_utc != right.start_utc) return left.start_utc < right.start_utc;
    if (left.position != right.position) return left.position < right.position;
    if (left.slot != right.slot) return left.slot < right.slot;
    return memcmp(left.event, right.event, STAFF_ID_BYTES) < 0;
}

static uint32_t first_bytes(const uint8_t *event_id) {
    uint32_t value = 0;
    for (int index = 0; index < FIRST_BYTES; index++) value |= (uint32_t)event_id[index] << (BITS_PER_BYTE * index);
    return value;
}

static void item_of(const shifts_person_shift *seen, contracts_item *result) {
    memset(result, 0, sizeof *result);
    result->start_utc = seen->shift.start_utc;
    result->end_utc = seen->shift.end_utc;
    result->person = seen->shift.person;
    result->position = seen->shift.position;
    result->slot = seen->shift.slot;
    result->flags = seen->shift.flags;
    result->night = eutime_night(seen->event.start_utc, CONTRACTS_UTC_OFFSET_S);
    memcpy(result->event, seen->event.identity, STAFF_ID_BYTES);
    result->event_first = first_bytes(seen->event.identity);
}

static bool eligible(const peek_run *run, const shifts_person_shift *seen) {
    if (seen->shift.start_utc < run->pick->from_utc || seen->shift.start_utc >= run->pick->to_utc) return false;
    return run->after == NULL || key_before(key_of_item(run->after), key_of_seen(seen));
}

static size_t peek(peek_run *run) {
    shifts_person_shift seen[PEEK];
    shifts_query query = {.person = run->pick->person, .from_utc = run->low, .to_utc = run->pick->to_utc};
    size_t count = shifts_of_person(run->pick->world->reader, &query, seen, PEEK);
    size_t best = PEEK;
    run->reach = run->low;
    for (size_t index = 0; index < count && index < PEEK; index++) {
        if (seen[index].shift.end_utc > run->reach) run->reach = seen[index].shift.end_utc;
        if (!eligible(run, &seen[index])) continue;
        if (best == PEEK || key_before(key_of_seen(&seen[index]), key_of_seen(&seen[best]))) best = index;
    }
    run->found = best < PEEK;
    if (run->found) item_of(&seen[best], run->result);
    return count;
}

static bool pick_ok(const contracts_pick *pick) {
    if (pick == NULL || pick->world == NULL || pick->person == 0) return false;
    return pick->world->reader != NULL && pick->world->reader->roster != NULL && pick->world->reader->calendar != NULL;
}

bool contracts_next_shift(const contracts_pick *pick, const contracts_item *after, contracts_item *result) {
    peek_run run = {.pick = pick, .after = after, .result = result};
    if (!pick_ok(pick) || result == NULL) return false;
    run.low = after != NULL && after->start_utc > pick->from_utc ? after->start_utc : pick->from_utc;
    for (size_t round = 0; round < ROUNDS_MAX && run.low < pick->to_utc; round++) {
        size_t count = peek(&run);
        if (run.found) return true;
        if (count <= PEEK || run.reach <= run.low) return false;
        run.low = run.reach;
    }
    return false;
}

bool contracts_item_minutes(const contracts_book *book, const contracts_item *item, contracts_minutes *result) {
    const staff_contract *contract = contracts_of(book, item->person, item->night);
    uint8_t break_minutes = contract == NULL ? 0 : contract->break_minutes;
    return contracts_shift_minutes(item->start_utc, item->end_utc, break_minutes, result);
}

void contracts_row_of_item(const contracts_item *item, staff_schedule_row *result) {
    memset(result, 0, sizeof *result);
    result->start_utc = item->start_utc;
    result->end_utc = item->end_utc;
    result->person = item->person;
    result->position = item->position;
    result->slot = item->slot;
    result->event_first = item->event_first;
}
