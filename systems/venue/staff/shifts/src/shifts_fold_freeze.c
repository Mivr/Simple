#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

static shifts_row frozen_row(const shifts_item *item) {
    shifts_row row;
    memset(&row, 0, sizeof row);
    row.position = item->position;
    row.slot = item->slot;
    row.flags = (uint8_t)(STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED | (item->flags & STAFF_ROW_ADDED));
    row.person = item->person;
    row.start_offset = item->start_offset;
    row.end_offset = item->end_offset;
    row.pay_cents = item->pay_cents;
    return row;
}

static uint16_t heads_without_row(const shifts_scope *scope) {
    shifts_item item;
    uint16_t open = 0;
    for (uint8_t head = 0; scope->defaults != NULL && head < scope->defaults->n_heads && head < 16; head++) {
        if (!shifts_head_at(scope->defaults, head, &item)) break;
        if (shifts_row_index(scope->entry, (shifts_place){item.position, item.slot}) == SHIFTS_NOT_FOUND) {
            open = (uint16_t)(open | (1u << head));
        }
    }
    return open;
}

static uint8_t keep_shown_rows(const shifts_scope *scope, shifts_entry *entry) {
    shifts_item item;
    uint8_t kept = 0;
    for (uint8_t index = 0; index < entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (shifts_classify(scope, &entry->row[index], &item)) entry->row[kept++] = frozen_row(&item);
    }
    return kept;
}

static uint8_t add_open_heads(const shifts_scope *scope, shifts_entry *entry, uint16_t open, uint8_t kept) {
    shifts_item item;
    for (uint8_t head = 0; scope->defaults != NULL && head < scope->defaults->n_heads && kept < SHIFTS_PER_EVENT;
         head++) {
        if (head >= 16 || (open & (1u << head)) == 0 || !shifts_head_at(scope->defaults, head, &item)) continue;
        item.pay_cents = shifts_position_pay(scope->roster, item.position);
        entry->row[kept++] = frozen_row(&item);
    }
    return kept;
}

static bool row_before(const shifts_row *left, const shifts_row *right) {
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static void sort_rows(shifts_entry *entry) {
    for (uint8_t index = 1; index < entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        shifts_row moved = entry->row[index];
        uint8_t place = index;
        for (; place > 0 && row_before(&moved, &entry->row[place - 1u]); place--) entry->row[place] = entry->row[place - 1u];
        entry->row[place] = moved;
    }
}

void shifts_freeze_entry(shifts_roster *state, uint32_t index, const staff_frozen *frozen) {
    shifts_entry *entry = &state->event[index];
    shifts_scope scope;
    uint16_t open;
    uint8_t kept;
    memset(&scope, 0, sizeof scope);
    scope.roster = state;
    scope.entry = entry;
    scope.defaults = shifts_applying(state, frozen->series, frozen->start_utc);
    scope.state = SHIFTS_STATE_PLANNED;
    open = heads_without_row(&scope);
    kept = keep_shown_rows(&scope, entry);
    if (kept < SHIFTS_PER_EVENT) memset(&entry->row[kept], 0, sizeof entry->row[0] * (size_t)(SHIFTS_PER_EVENT - kept));
    entry->n_rows = add_open_heads(&scope, entry, open, kept);
    sort_rows(entry);
    entry->start_utc = frozen->start_utc;
    entry->end_utc = frozen->end_utc;
    entry->state = SHIFTS_ENTRY_FROZEN;
    shifts_drop_stale_notes(state, index);
}
