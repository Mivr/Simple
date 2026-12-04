#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

enum { PEEK = 4, ROUNDS_MAX = SHIFTS_EVENTS_CAP * SHIFTS_PER_EVENT };

typedef struct {
    const view_report_subject *subject;
    uint32_t person;
    view_report_window window;
    const view_report_item *after;
    view_report_item *result;
    int64_t low;
    int64_t reach;
    bool found;
} peek_run;

typedef struct {
    int64_t start_utc;
    const uint8_t *event;
    uint8_t position;
    uint8_t slot;
} shift_key;

static shift_key key_of_seen(const shifts_person_shift *seen) {
    shift_key key = {seen->shift.start_utc, seen->event.identity, seen->shift.position, seen->shift.slot};
    return key;
}

static shift_key key_of_item(const view_report_item *item) {
    shift_key key = {item->start_utc, item->event, item->position, item->slot};
    return key;
}

static bool key_before(shift_key left, shift_key right) {
    if (left.start_utc != right.start_utc) return left.start_utc < right.start_utc;
    if (left.position != right.position) return left.position < right.position;
    if (left.slot != right.slot) return left.slot < right.slot;
    return memcmp(left.event, right.event, STAFF_ID_BYTES) < 0;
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

static bool eligible(const peek_run *run, const shifts_person_shift *seen) {
    if (seen->shift.start_utc < run->window.from_utc || seen->shift.start_utc >= run->window.to_utc) return false;
    return run->after == NULL || key_before(key_of_item(run->after), key_of_seen(seen));
}

static size_t peek(peek_run *run) {
    shifts_person_shift seen[PEEK];
    shifts_query query = {.person = run->person, .from_utc = run->low, .to_utc = run->window.to_utc};
    size_t count = shifts_of_person(&run->subject->reader, &query, seen, PEEK);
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

static bool next_shift(peek_run *run) {
    for (size_t round = 0; round < ROUNDS_MAX && run->low < run->window.to_utc; round++) {
        size_t count = peek(run);
        if (run->found) return true;
        if (count <= PEEK || run->reach <= run->low) return false;
        run->low = run->reach;
    }
    return false;
}

static bool first_after(peek_run *run, const view_report_item *after, view_report_item *result) {
    run->after = after;
    run->result = result;
    if (run->person == 0 || run->subject->roster == NULL || run->subject->calendar == NULL) return false;
    run->low = after != NULL && after->start_utc > run->window.from_utc ? after->start_utc : run->window.from_utc;
    return next_shift(run);
}

void view_report_each_shift(const view_report_scan *scan) {
    peek_run run = {.subject = scan->subject, .person = scan->person, .window = scan->window};
    view_report_item items[2];
    int current = 0;
    bool more = first_after(&run, NULL, &items[0]);
    while (more) {
        scan->visit(scan->context, &items[current]);
        more = first_after(&run, &items[current], &items[1 - current]);
        current = 1 - current;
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
