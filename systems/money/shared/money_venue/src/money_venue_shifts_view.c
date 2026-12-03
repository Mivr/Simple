#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static void orphan_of(const money_venue_held *entry, money_venue_shifts_event *result) {
    memset(result, 0, sizeof *result);
    memcpy(result->identity, entry->identity, MONEY_VENUE_ID_BYTES);
    result->state = MONEY_VENUE_STATE_ORPHAN;
}

static void calendar_part(const money_venue_venue *state, const money_venue_event *known,
                          money_venue_shifts_event *result) {
    result->calendar = known;
    if (!money_venue_event_series(state, known->core.event_id, result->series)) {
        memset(result->series, 0, MONEY_VENUE_ID_BYTES);
    }
}

static void started_of(const money_venue_venue *state, const money_venue_held *entry, const money_venue_event *known,
                       money_venue_shifts_event *result) {
    result->state = MONEY_VENUE_STATE_STARTED;
    result->start_utc = entry->start_utc;
    result->end_utc = entry->end_utc;
    if (known != NULL) calendar_part(state, known, result);
}

static void planned_of(const money_venue_venue *state, const money_venue_event *known,
                       money_venue_shifts_event *result) {
    result->state = MONEY_VENUE_STATE_PLANNED;
    result->start_utc = known->core.start_utc;
    result->end_utc = known->core.end_utc;
    calendar_part(state, known, result);
}

static void shape_event(const money_venue_venue *state, const money_venue_held *entry, const money_venue_event *known,
                        money_venue_shifts_event *result) {
    if (entry != NULL && entry->state == MONEY_VENUE_ENTRY_FROZEN) {
        started_of(state, entry, known, result);
    } else {
        planned_of(state, known, result);
    }
}

bool money_venue_shifts_event_of(const money_venue_venue *state, const uint8_t identity[16],
                                 money_venue_shifts_event *result) {
    const money_venue_held *entry;
    const money_venue_event *known;
    if (state == NULL || identity == NULL || result == NULL) return false;
    entry = money_venue_shifts_entry_of(&state->roster, identity);
    known = money_venue_event_of(state, identity);
    if (!money_venue_shifts_known_event(known)) known = NULL;
    if (entry == NULL && known == NULL) return false;
    if (known == NULL && entry->state == MONEY_VENUE_ENTRY_OPEN) {
        orphan_of(entry, result);
        return true;
    }
    memset(result, 0, sizeof *result);
    memcpy(result->identity, identity, MONEY_VENUE_ID_BYTES);
    shape_event(state, entry, known, result);
    return true;
}

static bool shift_before(const money_venue_shifts_shift *left, const money_venue_shifts_shift *right) {
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static void insert_shift(const money_venue_shifts_shift *added, money_venue_shifts_shift *result, size_t count,
                         size_t cap) {
    size_t place = count < cap ? count : cap;
    while (place > 0 && shift_before(added, &result[place - 1u])) {
        if (place < cap) result[place] = result[place - 1u];
        place--;
    }
    if (place < cap) result[place] = *added;
}

size_t money_venue_shifts_view(const money_venue_venue *state, const money_venue_shifts_event *event,
                               money_venue_shifts_shift *result, size_t cap) {
    money_venue_shifts_scope scope;
    money_venue_shifts_walk walk;
    money_venue_shifts_item item;
    size_t count = 0;
    if (state == NULL || event == NULL || result == NULL || cap == 0) return 0;
    money_venue_shifts_scope_of(&state->roster, event, &scope);
    money_venue_shifts_walk_start(&walk, &scope);
    while (money_venue_shifts_walk_next(&walk, &item)) {
        money_venue_shifts_shift shift;
        money_venue_shifts_shift_of(&scope, &item, &shift);
        insert_shift(&shift, result, count, cap);
        count++;
    }
    return count < cap ? count : cap;
}
