#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static money_venue_row frozen_row(const money_venue_shifts_item *item) {
    money_venue_row row;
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

static uint16_t heads_without_row(const money_venue_shifts_scope *scope) {
    money_venue_shifts_item item;
    uint16_t open = 0;
    for (uint8_t head = 0; scope->defaults != NULL && head < scope->defaults->n_heads && head < 16; head++) {
        if (!money_venue_shifts_head_at(scope->defaults, head, &item)) break;
        if (money_venue_shifts_row_index(scope->entry, (money_venue_shifts_place){item.position, item.slot}) == MONEY_VENUE_NOT_FOUND) {
            open = (uint16_t)(open | (1u << head));
        }
    }
    return open;
}

static uint8_t keep_shown_rows(const money_venue_shifts_scope *scope, money_venue_held *entry) {
    money_venue_shifts_item item;
    uint8_t kept = 0;
    for (uint8_t index = 0; index < entry->n_rows && index < MONEY_VENUE_PER_EVENT; index++) {
        if (money_venue_shifts_classify(scope, &entry->row[index], &item)) entry->row[kept++] = frozen_row(&item);
    }
    return kept;
}

static uint8_t add_open_heads(const money_venue_shifts_scope *scope, money_venue_held *entry, uint16_t open, uint8_t kept) {
    money_venue_shifts_item item;
    for (uint8_t head = 0; scope->defaults != NULL && head < scope->defaults->n_heads && kept < MONEY_VENUE_PER_EVENT;
         head++) {
        if (head >= 16 || (open & (1u << head)) == 0 || !money_venue_shifts_head_at(scope->defaults, head, &item)) continue;
        item.pay_cents = money_venue_shifts_position_pay(scope->roster, item.position);
        entry->row[kept++] = frozen_row(&item);
    }
    return kept;
}

static bool row_before(const money_venue_row *left, const money_venue_row *right) {
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static void sort_rows(money_venue_held *entry) {
    for (uint8_t index = 1; index < entry->n_rows && index < MONEY_VENUE_PER_EVENT; index++) {
        money_venue_row moved = entry->row[index];
        uint8_t place = index;
        for (; place > 0 && row_before(&moved, &entry->row[place - 1u]); place--) entry->row[place] = entry->row[place - 1u];
        entry->row[place] = moved;
    }
}

void money_venue_shifts_freeze_entry(money_venue_roster *state, uint32_t index, const staff_frozen *frozen) {
    money_venue_held *entry = &state->event[index];
    money_venue_shifts_scope scope;
    uint16_t open;
    uint8_t kept;
    memset(&scope, 0, sizeof scope);
    scope.roster = state;
    scope.entry = entry;
    scope.defaults = money_venue_shifts_applying(state, frozen->series, frozen->start_utc);
    scope.state = MONEY_VENUE_STATE_PLANNED;
    open = heads_without_row(&scope);
    kept = keep_shown_rows(&scope, entry);
    if (kept < MONEY_VENUE_PER_EVENT) memset(&entry->row[kept], 0, sizeof entry->row[0] * (size_t)(MONEY_VENUE_PER_EVENT - kept));
    entry->n_rows = add_open_heads(&scope, entry, open, kept);
    sort_rows(entry);
    entry->start_utc = frozen->start_utc;
    entry->end_utc = frozen->end_utc;
    entry->state = MONEY_VENUE_ENTRY_FROZEN;
}
