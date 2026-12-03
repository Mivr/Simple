#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

uint32_t shifts_claim_entry(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]) {
    uint32_t index = shifts_free_entry(state);
    if (index == SHIFTS_NOT_FOUND) return index;
    memset(&state->event[index], 0, sizeof state->event[index]);
    memcpy(state->event[index].identity, identity, STAFF_ID_BYTES);
    state->event[index].state = SHIFTS_ENTRY_OPEN;
    shifts_count_up(&state->n_events);
    return index;
}

static uint32_t entry_or_claim(shifts_roster *state, const uint8_t identity[STAFF_ID_BYTES]) {
    uint32_t index = shifts_entry_at(state, identity);
    return index != SHIFTS_NOT_FOUND ? index : shifts_claim_entry(state, identity);
}

static shifts_row row_of_fact(const staff_shift_row *event) {
    shifts_row row = {.position = event->position, .slot = event->slot, .flags = event->flags,
                      .person = event->person, .start_offset = event->start_offset, .end_offset = event->end_offset,
                      .pay_cents = event->pay_cents};
    return row;
}

static bool put_row(shifts_entry *entry, const shifts_row *row) {
    uint32_t index = shifts_row_index(entry, (shifts_place){row->position, row->slot});
    if (index == SHIFTS_NOT_FOUND) {
        if (entry->n_rows >= SHIFTS_PER_EVENT) return false;
        index = entry->n_rows++;
    }
    entry->row[index] = *row;
    return true;
}

void shifts_roster_on_row_set(shifts_roster *state, const ev_head *head, const staff_shift_row *event) {
    shifts_row row = row_of_fact(event);
    uint32_t index = SHIFTS_NOT_FOUND;
    (void)head;
    if (event->position != 0 && event->slot != 0) index = entry_or_claim(state, event->event);
    if (index == SHIFTS_NOT_FOUND || !put_row(&state->event[index], &row)) {
        shifts_count_up(&state->n_unapplied);
        return;
    }
    if ((event->flags & STAFF_ROW_REMOVED) != 0) {
        shifts_drop_note(state, event->event, (shifts_place){event->position, event->slot});
    }
}

static void free_entry(shifts_roster *state, uint32_t index) {
    shifts_drop_stale_notes(state, index);
    memset(&state->event[index], 0, sizeof state->event[index]);
    shifts_count_down(&state->n_events);
}

static void take_row_out(shifts_entry *entry, uint32_t row) {
    if (entry->n_rows == 0 || entry->n_rows > SHIFTS_PER_EVENT) return;
    for (uint32_t index = row; index + 1u < entry->n_rows && index + 1u < SHIFTS_PER_EVENT; index++) {
        entry->row[index] = entry->row[index + 1u];
    }
    entry->n_rows--;
    memset(&entry->row[entry->n_rows], 0, sizeof entry->row[0]);
}

void shifts_roster_on_row_dropped(shifts_roster *state, const ev_head *head, const staff_row_drop *event) {
    shifts_place place = {event->position, event->slot};
    uint32_t index = shifts_entry_at(state, event->event);
    uint32_t row;
    (void)head;
    if (index == SHIFTS_NOT_FOUND) return;
    row = shifts_row_index(&state->event[index], place);
    if (row == SHIFTS_NOT_FOUND) return;
    take_row_out(&state->event[index], row);
    shifts_drop_note(state, event->event, place);
    if (state->event[index].state == SHIFTS_ENTRY_OPEN && state->event[index].n_rows == 0) free_entry(state, index);
}

void shifts_roster_on_event_frozen(shifts_roster *state, const ev_head *head, const staff_frozen *event) {
    uint32_t index = shifts_entry_at(state, event->event);
    (void)head;
    if (index != SHIFTS_NOT_FOUND && state->event[index].state == SHIFTS_ENTRY_FROZEN) return;
    if (index == SHIFTS_NOT_FOUND) index = shifts_claim_entry(state, event->event);
    if (index == SHIFTS_NOT_FOUND) {
        shifts_count_up(&state->n_unapplied);
        return;
    }
    shifts_freeze_entry(state, index, event);
}
