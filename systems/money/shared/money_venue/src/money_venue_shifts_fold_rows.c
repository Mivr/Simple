#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

uint32_t money_venue_shifts_claim_entry(money_venue_roster *state, const uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    uint32_t index = money_venue_shifts_free_entry(state);
    if (index == MONEY_VENUE_NOT_FOUND) return index;
    memset(&state->event[index], 0, sizeof state->event[index]);
    memcpy(state->event[index].identity, identity, MONEY_VENUE_ID_BYTES);
    state->event[index].state = MONEY_VENUE_ENTRY_OPEN;
    money_venue_shifts_count_up(&state->n_events);
    return index;
}

static uint32_t entry_or_claim(money_venue_roster *state, const uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    uint32_t index = money_venue_shifts_entry_at(state, identity);
    return index != MONEY_VENUE_NOT_FOUND ? index : money_venue_shifts_claim_entry(state, identity);
}

static money_venue_row row_of_fact(const staff_shift_row *event) {
    money_venue_row row = {.position = event->position, .slot = event->slot, .flags = event->flags,
                           .person = event->person, .start_offset = event->start_offset,
                           .end_offset = event->end_offset, .pay_cents = event->pay_cents};
    return row;
}

static bool put_row(money_venue_held *entry, const money_venue_row *row) {
    uint32_t index = money_venue_shifts_row_index(entry, (money_venue_shifts_place){row->position, row->slot});
    if (index == MONEY_VENUE_NOT_FOUND) {
        if (entry->n_rows >= MONEY_VENUE_PER_EVENT) return false;
        index = entry->n_rows++;
    }
    entry->row[index] = *row;
    return true;
}

void money_venue_apply_row_set(money_venue_roster *state, const staff_shift_row *event) {
    money_venue_row row = row_of_fact(event);
    uint32_t index = MONEY_VENUE_NOT_FOUND;
    if (event->position != 0 && event->slot != 0) index = entry_or_claim(state, event->event);
    if (index == MONEY_VENUE_NOT_FOUND || !put_row(&state->event[index], &row)) {
        money_venue_shifts_count_up(&state->n_unapplied);
        return;
    }
}

static void free_entry(money_venue_roster *state, uint32_t index) {
    memset(&state->event[index], 0, sizeof state->event[index]);
    money_venue_shifts_count_down(&state->n_events);
}

static void take_row_out(money_venue_held *entry, uint32_t row) {
    if (entry->n_rows == 0 || entry->n_rows > MONEY_VENUE_PER_EVENT) return;
    for (uint32_t index = row; index + 1u < entry->n_rows && index + 1u < MONEY_VENUE_PER_EVENT; index++) {
        entry->row[index] = entry->row[index + 1u];
    }
    entry->n_rows--;
    memset(&entry->row[entry->n_rows], 0, sizeof entry->row[0]);
}

void money_venue_apply_row_dropped(money_venue_roster *state, const staff_row_drop *event) {
    money_venue_shifts_place place = {event->position, event->slot};
    uint32_t index = money_venue_shifts_entry_at(state, event->event);
    uint32_t row;
    if (index == MONEY_VENUE_NOT_FOUND) return;
    row = money_venue_shifts_row_index(&state->event[index], place);
    if (row == MONEY_VENUE_NOT_FOUND) return;
    take_row_out(&state->event[index], row);
    if (state->event[index].state == MONEY_VENUE_ENTRY_OPEN && state->event[index].n_rows == 0) free_entry(state, index);
}

void money_venue_apply_event_frozen(money_venue_roster *state, const staff_frozen *event) {
    uint32_t index = money_venue_shifts_entry_at(state, event->event);
    if (index != MONEY_VENUE_NOT_FOUND && state->event[index].state == MONEY_VENUE_ENTRY_FROZEN) return;
    if (index == MONEY_VENUE_NOT_FOUND) index = money_venue_shifts_claim_entry(state, event->event);
    if (index == MONEY_VENUE_NOT_FOUND) {
        money_venue_shifts_count_up(&state->n_unapplied);
        return;
    }
    money_venue_shifts_freeze_entry(state, index, event);
}
