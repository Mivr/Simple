#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static void item_of_row(const money_venue_shifts_scope *scope, const money_venue_row *row, money_venue_shifts_item *result) {
    memset(result, 0, sizeof *result);
    result->position = row->position;
    result->slot = row->slot;
    result->flags = row->flags;
    result->person = row->person;
    result->start_offset = row->start_offset;
    result->end_offset = row->end_offset;
    result->pay_cents = (row->flags & STAFF_ROW_PAY_FIXED) != 0 ? row->pay_cents
                                                              : money_venue_shifts_position_pay(scope->roster, row->position);
}

static bool overlay_default(const money_venue_row *row, const money_venue_line *line, money_venue_shifts_item *result) {
    if ((row->flags & STAFF_ROW_REMOVED) != 0) return false;
    result->source = MONEY_VENUE_FROM_DEFAULTS;
    if ((row->flags & STAFF_ROW_TIMES_FIXED) == 0) {
        result->start_offset = line->start_offset;
        result->end_offset = line->end_offset;
    }
    return true;
}

bool money_venue_shifts_classify(const money_venue_shifts_scope *scope, const money_venue_row *row, money_venue_shifts_item *result) {
    const money_venue_line *line = NULL;
    bool added = (row->flags & STAFF_ROW_ADDED) != 0;
    item_of_row(scope, row, result);
    if (scope->state == MONEY_VENUE_STATE_STARTED) {
        result->source = added ? MONEY_VENUE_ADDED : MONEY_VENUE_FROM_DEFAULTS;
        return true;
    }
    if (scope->defaults != NULL) line = money_venue_shifts_find_head(scope->defaults, (money_venue_shifts_place){row->position, row->slot});
    if (line != NULL) return overlay_default(row, line, result);
    if (added) {
        result->source = MONEY_VENUE_ADDED;
        return true;
    }
    result->source = MONEY_VENUE_KEPT;
    return row->person != 0;
}

void money_venue_shifts_walk_start(money_venue_shifts_walk *walk, const money_venue_shifts_scope *scope) {
    memset(walk, 0, sizeof *walk);
    walk->scope = *scope;
}

static bool next_head(money_venue_shifts_walk *walk, money_venue_shifts_item *result) {
    const money_venue_defaults *defaults = walk->scope.defaults;
    while (defaults != NULL && walk->head < defaults->n_heads && walk->taken < MONEY_VENUE_PER_EVENT) {
        if (!money_venue_shifts_head_at(defaults, walk->head++, result)) return false;
        if (money_venue_shifts_row_index(walk->scope.entry, (money_venue_shifts_place){result->position, result->slot}) != MONEY_VENUE_NOT_FOUND) continue;
        result->source = MONEY_VENUE_FROM_DEFAULTS;
        result->pay_cents = money_venue_shifts_position_pay(walk->scope.roster, result->position);
        walk->taken++;
        return true;
    }
    return false;
}

bool money_venue_shifts_walk_next(money_venue_shifts_walk *walk, money_venue_shifts_item *result) {
    const money_venue_held *entry = walk->scope.entry;
    while (entry != NULL && walk->row < entry->n_rows && walk->row < MONEY_VENUE_PER_EVENT) {
        const money_venue_row *row = &entry->row[walk->row++];
        if (money_venue_shifts_classify(&walk->scope, row, result)) {
            walk->taken++;
            return true;
        }
    }
    return next_head(walk, result);
}

void money_venue_shifts_scope_of(const money_venue_roster *roster, const money_venue_shifts_event *event, money_venue_shifts_scope *result) {
    memset(result, 0, sizeof *result);
    result->roster = roster;
    result->entry = money_venue_shifts_entry_of(roster, event->identity);
    result->state = event->state;
    result->start_utc = event->start_utc;
    result->end_utc = event->end_utc;
    if (event->state == MONEY_VENUE_STATE_PLANNED) result->defaults = money_venue_shifts_applying(roster, event->series, event->start_utc);
}

void money_venue_shifts_shift_of(const money_venue_shifts_scope *scope, const money_venue_shifts_item *item, money_venue_shifts_shift *result) {
    memset(result, 0, sizeof *result);
    result->position = item->position;
    result->slot = item->slot;
    result->source = item->source;
    result->flags = item->flags;
    result->person = item->person;
    result->pay_cents = item->pay_cents;
    result->start_offset = item->start_offset;
    result->end_offset = item->end_offset;
    if (scope->state == MONEY_VENUE_STATE_ORPHAN) return;
    result->start_utc = money_venue_shifts_clamped_add(scope->start_utc, 60 * (int64_t)item->start_offset);
    result->end_utc = money_venue_shifts_clamped_add(scope->end_utc, 60 * (int64_t)item->end_offset);
}
