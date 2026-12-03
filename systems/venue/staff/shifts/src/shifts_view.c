#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static void orphan_of(const shifts_entry *entry, shifts_event *result) {
    memset(result, 0, sizeof *result);
    memcpy(result->identity, entry->identity, STAFF_ID_BYTES);
    result->state = SHIFTS_STATE_ORPHAN;
}

static void calendar_part(const venue_calendar_calendar *calendar, const venue_calendar_entry *known,
                          shifts_event *result) {
    result->calendar = known;
    if (!venue_calendar_event_series(calendar, known->core.event_id, result->series)) {
        memset(result->series, 0, STAFF_ID_BYTES);
    }
}

static void started_of(const shifts_reader *reader, const shifts_entry *entry, const venue_calendar_entry *known,
                       shifts_event *result) {
    result->state = SHIFTS_STATE_STARTED;
    result->start_utc = entry->start_utc;
    result->end_utc = entry->end_utc;
    if (known != NULL) calendar_part(reader->calendar, known, result);
}

static void planned_of(const shifts_reader *reader, const venue_calendar_entry *known, shifts_event *result) {
    result->state = SHIFTS_STATE_PLANNED;
    result->start_utc = known->core.start_utc;
    result->end_utc = known->core.end_utc;
    calendar_part(reader->calendar, known, result);
}

static void shape_event(const shifts_reader *reader, const shifts_entry *entry, const venue_calendar_entry *known,
                        shifts_event *result) {
    if (entry != NULL && entry->state == SHIFTS_ENTRY_FROZEN) {
        started_of(reader, entry, known, result);
    } else {
        planned_of(reader, known, result);
    }
}

bool shifts_event_of(const shifts_reader *reader, const uint8_t identity[STAFF_ID_BYTES], shifts_event *result) {
    const shifts_entry *entry;
    const venue_calendar_entry *known;
    if (!shifts_reader_ok(reader) || identity == NULL || result == NULL) return false;
    entry = shifts_entry_of(reader->roster, identity);
    known = venue_calendar_event(reader->calendar, identity);
    if (!shifts_known_event(known)) known = NULL;
    if (entry == NULL && known == NULL) return false;
    if (known == NULL && entry->state == SHIFTS_ENTRY_OPEN) {
        orphan_of(entry, result);
        return true;
    }
    memset(result, 0, sizeof *result);
    memcpy(result->identity, identity, STAFF_ID_BYTES);
    shape_event(reader, entry, known, result);
    return true;
}

static bool shift_before(const shifts_shift *left, const shifts_shift *right) {
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static void insert_shift(const shifts_shift *added, shifts_shift *result, size_t count, size_t cap) {
    size_t place = count < cap ? count : cap;
    while (place > 0 && shift_before(added, &result[place - 1u])) {
        if (place < cap) result[place] = result[place - 1u];
        place--;
    }
    if (place < cap) result[place] = *added;
}

size_t shifts_view(const shifts_roster *roster, const shifts_event *event, shifts_shift *result, size_t cap) {
    shifts_scope scope;
    shifts_walk walk;
    shifts_item item;
    size_t count = 0;
    if (roster == NULL || event == NULL || result == NULL || cap == 0) return 0;
    shifts_scope_of(roster, event, &scope);
    shifts_walk_start(&walk, &scope);
    while (shifts_walk_next(&walk, &item)) {
        shifts_shift shift;
        shifts_shift_of(&scope, &item, &shift);
        insert_shift(&shift, result, count, cap);
        count++;
    }
    return count < cap ? count : cap;
}

size_t shifts_orphans(const shifts_reader *reader, shifts_event *result, size_t cap) {
    size_t count = 0;
    if (!shifts_reader_ok(reader) || (result == NULL && cap != 0)) return 0;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &reader->roster->event[index];
        if (entry->state != SHIFTS_ENTRY_OPEN) continue;
        if (shifts_known_event(venue_calendar_event(reader->calendar, entry->identity))) continue;
        if (count < cap) orphan_of(entry, &result[count]);
        count++;
    }
    return count;
}
