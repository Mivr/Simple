#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

static bool seen_before(const shifts_person_shift *left, const shifts_person_shift *right) {
    if (left->shift.start_utc != right->shift.start_utc) return left->shift.start_utc < right->shift.start_utc;
    if (left->shift.position != right->shift.position) return left->shift.position < right->shift.position;
    if (left->shift.slot != right->shift.slot) return left->shift.slot < right->shift.slot;
    return memcmp(left->event.identity, right->event.identity, STAFF_ID_BYTES) < 0;
}

static void settle_ties(shifts_person_shift *seen, size_t count) {
    for (size_t index = 1; index < count; index++) {
        shifts_person_shift moved = seen[index];
        size_t place = index;
        while (place > 0 && seen_before(&moved, &seen[place - 1u])) {
            seen[place] = seen[place - 1u];
            place--;
        }
        seen[place] = moved;
    }
}

static void item_of(const shifts_person_shift *seen, view_report_item *result) {
    memset(result, 0, sizeof *result);
    result->start_utc = seen->shift.start_utc;
    result->end_utc = seen->shift.end_utc;
    result->person = seen->shift.person;
    result->position = seen->shift.position;
    result->slot = seen->shift.slot;
    result->flags = seen->shift.flags;
    result->night = eutime_night(view_report_clamp_utc(seen->event.start_utc), VENUE_CALENDAR_UTC_OFFSET_S);
    memcpy(result->event, seen->event.identity, STAFF_ID_BYTES);
}

static size_t fetch(const view_report_scan *scan, shifts_person_shift *seen) {
    shifts_query query = {.person = scan->person, .from_utc = scan->window.from_utc, .to_utc = scan->window.to_utc};
    size_t count;
    if (scan->person == 0 || scan->subject->roster == NULL || scan->subject->calendar == NULL) return 0;
    count = shifts_of_person(&scan->subject->reader, &query, seen, SHIFTS_EVENTS_CAP);
    return count < SHIFTS_EVENTS_CAP ? count : SHIFTS_EVENTS_CAP;
}

size_t view_report_shift_load(const view_report_scan *scan) {
    shifts_person_shift *seen = scan->subject->scratch->seen[scan->buffer];
    size_t count = fetch(scan, seen);
    settle_ties(seen, count);
    return count;
}

bool view_report_shift_take(const view_report_scan *scan, size_t index, view_report_item *item) {
    const shifts_person_shift *seen = &scan->subject->scratch->seen[scan->buffer][index];
    if (seen->shift.start_utc < scan->window.from_utc || seen->shift.start_utc >= scan->window.to_utc) return false;
    item_of(seen, item);
    return true;
}

void view_report_each_shift(const view_report_scan *scan) {
    size_t count = view_report_shift_load(scan);
    view_report_item item;
    for (size_t index = 0; index < count; index++) {
        if (view_report_shift_take(scan, index, &item)) scan->visit(scan->context, &item);
    }
}

bool view_report_shift_minutes(const view_report_subject *subject, const view_report_item *item,
                               contracts_minutes *minutes) {
    const staff_contract *contract = contracts_of(subject->book, item->person, item->night);
    uint8_t break_minutes = contract == NULL ? 0 : contract->break_minutes;
    return contracts_shift_minutes(item->start_utc, item->end_utc, break_minutes, minutes);
}

int64_t view_report_night_start(int32_t night) {
    return eutime_night_start_utc(night, VENUE_CALENDAR_UTC_OFFSET_S);
}

uint32_t view_report_next_person(const view_report_subject *subject, uint32_t after) {
    uint32_t best = 0;
    for (uint32_t entry = 0; entry < SHIFTS_EVENTS_CAP; entry++) {
        const shifts_entry *held = &subject->roster->event[entry];
        if (held->state == SHIFTS_ENTRY_FREE) continue;
        for (uint32_t row = 0; row < held->n_rows && row < SHIFTS_PER_EVENT; row++) {
            uint32_t person = held->row[row].person;
            if (person > after && (best == 0 || person < best)) best = person;
        }
    }
    return best;
}

static bool declared_in(const staff_contract *contract, const view_report_range *range) {
    if (contract->kind < STAFF_KIND_PART_TIME || contract->kind > STAFF_KIND_OWNER) return false;
    if (contract->start_day > range->to_day) return false;
    return contract->end_day == 0 || contract->end_day >= range->from_day;
}

static uint32_t held_contracts(const view_report_subject *subject) {
    return subject->book->n_contracts < CONTRACTS_CAP ? subject->book->n_contracts : CONTRACTS_CAP;
}

uint32_t view_report_next_declared(const view_report_subject *subject, uint32_t after, const view_report_range *range) {
    uint32_t best = 0;
    for (uint32_t index = 0; index < held_contracts(subject); index++) {
        const staff_contract *contract = &subject->book->contract[index];
        if (!declared_in(contract, range) || contract->person <= after) continue;
        if (best == 0 || contract->person < best) best = contract->person;
    }
    return best;
}

const staff_contract *view_report_contract_in(const view_report_subject *subject, uint32_t person,
                                              const view_report_range *range) {
    const staff_contract *found = NULL;
    for (uint32_t index = 0; index < held_contracts(subject); index++) {
        const staff_contract *contract = &subject->book->contract[index];
        if (contract->person != person || !declared_in(contract, range)) continue;
        if (found == NULL || contract->start_day > found->start_day) found = contract;
    }
    return found;
}
