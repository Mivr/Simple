#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct range_state {
    const shifts_reader *reader;
    venue_calendar_span span;
    shifts_event *out;
    size_t cap;
    size_t count;
    size_t considered;
} range_state;

static bool event_before(const shifts_event *left, const shifts_event *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    return memcmp(left->identity, right->identity, STAFF_ID_BYTES) < 0;
}

static void insert_event(range_state *range, const shifts_event *added) {
    size_t place = range->count < range->cap ? range->count : range->cap;
    if (added->start_utc < range->span.from_utc || added->start_utc >= range->span.to_utc) return;
    while (place > 0 && event_before(added, &range->out[place - 1u])) {
        if (place < range->cap) range->out[place] = range->out[place - 1u];
        place--;
    }
    if (place < range->cap) range->out[place] = *added;
    range->count++;
}

static bool take_calendar_event(void *context, const venue_calendar_entry *entry) {
    range_state *range = context;
    shifts_event event;
    if (range->considered >= SHIFTS_RANGE_CAP) return false;
    range->considered++;
    if (shifts_event_of(range->reader, entry->core.event_id, &event)) insert_event(range, &event);
    return true;
}

static void take_started_left(range_state *range) {
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &range->reader->roster->event[index];
        shifts_event event;
        if (entry->state != SHIFTS_ENTRY_FROZEN) continue;
        if (shifts_known_event(venue_calendar_event(range->reader->calendar, entry->identity))) continue;
        if (shifts_event_of(range->reader, entry->identity, &event)) insert_event(range, &event);
    }
}

size_t shifts_events_between(const shifts_reader *reader, const venue_calendar_span *span, shifts_event *out,
                             size_t cap) {
    range_state range;
    if (!shifts_reader_ok(reader) || span == NULL) return 0;
    if ((out == NULL && cap != 0) || span->from_utc >= span->to_utc) return 0;
    memset(&range, 0, sizeof range);
    range.reader = reader;
    range.span = *span;
    range.out = out;
    range.cap = cap;
    shifts_scan(reader->calendar, span, take_calendar_event, &range);
    take_started_left(&range);
    return range.count;
}

typedef struct mine_state {
    const shifts_roster *roster;
    shifts_query query;
    shifts_person_shift *out;
    size_t cap;
    size_t count;
} mine_state;

static bool mine_before(const shifts_person_shift *left, const shifts_person_shift *right) {
    int order;
    if (left->shift.start_utc != right->shift.start_utc) return left->shift.start_utc < right->shift.start_utc;
    order = memcmp(left->event.identity, right->event.identity, STAFF_ID_BYTES);
    if (order != 0) return order < 0;
    if (left->shift.position != right->shift.position) return left->shift.position < right->shift.position;
    return left->shift.slot < right->shift.slot;
}

static void insert_mine(mine_state *mine, const shifts_person_shift *added) {
    size_t place = mine->count < mine->cap ? mine->count : mine->cap;
    while (place > 0 && mine_before(added, &mine->out[place - 1u])) {
        if (place < mine->cap) mine->out[place] = mine->out[place - 1u];
        place--;
    }
    if (place < mine->cap) mine->out[place] = *added;
    mine->count++;
}

static bool holds_row_of(const shifts_entry *entry, uint32_t person) {
    for (uint32_t index = 0; index < entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (entry->row[index].person == person) return true;
    }
    return false;
}

static void take_shifts_of(mine_state *mine, const shifts_event *event) {
    shifts_scope scope;
    shifts_walk walk;
    shifts_item item;
    shifts_person_shift found;
    shifts_scope_of(mine->roster, event, &scope);
    shifts_walk_start(&walk, &scope);
    while (shifts_walk_next(&walk, &item)) {
        if (item.person != mine->query.person) continue;
        found.event = *event;
        shifts_shift_of(&scope, &item, &found.shift);
        if (found.shift.start_utc < mine->query.to_utc && found.shift.end_utc > mine->query.from_utc) {
            insert_mine(mine, &found);
        }
    }
}

static void take_entry(const shifts_reader *reader, mine_state *mine, const shifts_entry *entry) {
    shifts_event event;
    if (entry->state == SHIFTS_ENTRY_FREE || !holds_row_of(entry, mine->query.person)) return;
    if (!shifts_event_of(reader, entry->identity, &event) || event.state == SHIFTS_STATE_ORPHAN) return;
    take_shifts_of(mine, &event);
}

size_t shifts_of_person(const shifts_reader *reader, const shifts_query *query, shifts_person_shift *out, size_t cap) {
    mine_state mine = {.count = 0};
    if (!shifts_reader_ok(reader) || query == NULL || query->person == 0 || (out == NULL && cap != 0)) return 0;
    mine.roster = reader->roster;
    mine.query = *query;
    mine.out = out;
    mine.cap = cap;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) take_entry(reader, &mine, &reader->roster->event[index]);
    return mine.count;
}
