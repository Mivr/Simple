#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static void item_of_row(const shifts_scope *scope, const shifts_row *row, shifts_item *result) {
    memset(result, 0, sizeof *result);
    result->position = row->position;
    result->slot = row->slot;
    result->flags = row->flags;
    result->person = row->person;
    result->start_offset = row->start_offset;
    result->end_offset = row->end_offset;
    result->pay_cents = (row->flags & STAFF_ROW_PAY_FIXED) != 0 ? row->pay_cents
                                                              : shifts_position_pay(scope->roster, row->position);
}

static bool overlay_default(const shifts_row *row, const shifts_line *line, shifts_item *result) {
    if ((row->flags & STAFF_ROW_REMOVED) != 0) return false;
    result->source = SHIFTS_FROM_DEFAULTS;
    if ((row->flags & STAFF_ROW_TIMES_FIXED) == 0) {
        result->start_offset = line->start_offset;
        result->end_offset = line->end_offset;
    }
    return true;
}

bool shifts_classify(const shifts_scope *scope, const shifts_row *row, shifts_item *result) {
    const shifts_line *line = NULL;
    bool added = (row->flags & STAFF_ROW_ADDED) != 0;
    item_of_row(scope, row, result);
    if (scope->state == SHIFTS_STATE_STARTED) {
        result->source = added ? SHIFTS_ADDED : SHIFTS_FROM_DEFAULTS;
        return true;
    }
    if (scope->defaults != NULL) line = shifts_find_head(scope->defaults, (shifts_place){row->position, row->slot});
    if (line != NULL) return overlay_default(row, line, result);
    if (added) {
        result->source = SHIFTS_ADDED;
        return true;
    }
    result->source = SHIFTS_KEPT;
    return row->person != 0;
}

void shifts_walk_start(shifts_walk *walk, const shifts_scope *scope) {
    memset(walk, 0, sizeof *walk);
    walk->scope = *scope;
}

static bool next_head(shifts_walk *walk, shifts_item *result) {
    const shifts_series *defaults = walk->scope.defaults;
    while (defaults != NULL && walk->head < defaults->n_heads && walk->taken < SHIFTS_PER_EVENT) {
        if (!shifts_head_at(defaults, walk->head++, result)) return false;
        if (shifts_row_index(walk->scope.entry, (shifts_place){result->position, result->slot}) != SHIFTS_NOT_FOUND) continue;
        result->source = SHIFTS_FROM_DEFAULTS;
        result->pay_cents = shifts_position_pay(walk->scope.roster, result->position);
        walk->taken++;
        return true;
    }
    return false;
}

bool shifts_walk_next(shifts_walk *walk, shifts_item *result) {
    const shifts_entry *entry = walk->scope.entry;
    while (entry != NULL && walk->row < entry->n_rows && walk->row < SHIFTS_PER_EVENT) {
        const shifts_row *row = &entry->row[walk->row++];
        if (shifts_classify(&walk->scope, row, result)) {
            walk->taken++;
            return true;
        }
    }
    return next_head(walk, result);
}

void shifts_scope_of(const shifts_roster *roster, const shifts_event *event, shifts_scope *result) {
    memset(result, 0, sizeof *result);
    result->roster = roster;
    result->entry = shifts_entry_of(roster, event->identity);
    result->state = event->state;
    result->start_utc = event->start_utc;
    result->end_utc = event->end_utc;
    if (event->state == SHIFTS_STATE_PLANNED) result->defaults = shifts_applying(roster, event->series, event->start_utc);
}

bool shifts_scope_for(const shifts_reader *reader, const uint8_t identity[STAFF_ID_BYTES], shifts_scope *result) {
    shifts_event event;
    if (!shifts_reader_ok(reader) || identity == NULL || result == NULL) return false;
    if (!shifts_event_of(reader, identity, &event)) {
        memset(result, 0, sizeof *result);
        result->roster = reader->roster;
        return false;
    }
    shifts_scope_of(reader->roster, &event, result);
    return true;
}

void shifts_shift_of(const shifts_scope *scope, const shifts_item *item, shifts_shift *result) {
    memset(result, 0, sizeof *result);
    result->position = item->position;
    result->slot = item->slot;
    result->source = item->source;
    result->flags = item->flags;
    result->person = item->person;
    result->pay_cents = item->pay_cents;
    result->start_offset = item->start_offset;
    result->end_offset = item->end_offset;
    if (scope->state == SHIFTS_STATE_ORPHAN) return;
    result->start_utc = shifts_clamped_add(scope->start_utc, 60 * (int64_t)item->start_offset);
    result->end_utc = shifts_clamped_add(scope->end_utc, 60 * (int64_t)item->end_offset);
}
