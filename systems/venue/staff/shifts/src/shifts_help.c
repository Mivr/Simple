#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

bool shifts_find_shift(const shifts_scope *scope, shifts_place place, shifts_item *result) {
    shifts_walk walk;
    shifts_walk_start(&walk, scope);
    while (shifts_walk_next(&walk, result)) {
        if (result->position == place.position && result->slot == place.slot) return true;
    }
    return false;
}

size_t shifts_count_shifts(const shifts_scope *scope) {
    shifts_walk walk;
    shifts_item item;
    size_t count = 0;
    shifts_walk_start(&walk, scope);
    while (shifts_walk_next(&walk, &item)) count++;
    return count;
}

bool shifts_other_holder(const shifts_scope *scope, uint32_t person, shifts_place place, shifts_item *result) {
    shifts_walk walk;
    shifts_walk_start(&walk, scope);
    while (shifts_walk_next(&walk, result)) {
        if (result->person == person && (result->position != place.position || result->slot != place.slot)) return true;
    }
    return false;
}

unsigned shifts_top_slot(const shifts_scope *scope, uint8_t position) {
    shifts_walk walk;
    shifts_item item;
    unsigned top = 0;
    shifts_walk_start(&walk, scope);
    while (shifts_walk_next(&walk, &item)) {
        if (item.position == position && item.slot > top) top = item.slot;
    }
    for (uint32_t index = 0; scope->entry != NULL && index < scope->entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        const shifts_row *row = &scope->entry->row[index];
        if (row->position == position && row->slot > top) top = row->slot;
    }
    return top;
}

bool shifts_takes_work(const shifts_scope *scope) {
    return scope->state == SHIFTS_STATE_PLANNED || scope->state == SHIFTS_STATE_STARTED;
}

uint8_t shifts_room_problem(const shifts_scope *scope) {
    if (scope->entry == NULL && shifts_free_entry(scope->roster) == SHIFTS_NOT_FOUND) {
        return STAFF_SHIFT_REASON_FULL_EVENTS;
    }
    if (scope->entry != NULL && scope->entry->n_rows >= SHIFTS_PER_EVENT) return STAFF_SHIFT_REASON_FULL_EVENT;
    return 0;
}

shifts_row shifts_row_for(const shifts_scope *scope, const shifts_item *item) {
    shifts_row row;
    uint32_t index = shifts_row_index(scope->entry, (shifts_place){item->position, item->slot});
    if (index != SHIFTS_NOT_FOUND) return scope->entry->row[index];
    memset(&row, 0, sizeof row);
    row.position = item->position;
    row.slot = item->slot;
    row.start_offset = item->start_offset;
    row.end_offset = item->end_offset;
    row.pay_cents = SHIFTS_NO_PAY;
    return row;
}
