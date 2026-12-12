#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

void shifts_count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

void shifts_count_down(uint32_t *counter) {
    if (*counter > 0) (*counter)--;
}

void shifts_drop_note(shifts_roster *state, const uint8_t event[STAFF_ID_BYTES], shifts_place place) {
    uint32_t index = shifts_note_at(state, event, place);
    if (index == SHIFTS_NOT_FOUND) return;
    memset(&state->note[index], 0, sizeof state->note[index]);
    shifts_count_down(&state->n_notes);
}

void shifts_drop_stale_notes(shifts_roster *state, uint32_t index) {
    const shifts_entry *entry = &state->event[index];
    for (uint32_t cursor = 0; cursor < SHIFTS_NOTES_CAP; cursor++) {
        shifts_note *note = &state->note[cursor];
        if (note->position == 0 || !shifts_same_id(note->event, entry->identity)) continue;
        if (shifts_row_index(entry, (shifts_place){note->position, note->slot}) != SHIFTS_NOT_FOUND) continue;
        memset(note, 0, sizeof *note);
        shifts_count_down(&state->n_notes);
    }
}

void shifts_roster_on_position_set(shifts_roster *state, const ev_head *head, const staff_position *event) {
    shifts_position *held;
    (void)head;
    if (event->position == 0 || event->position > SHIFTS_POSITIONS_CAP) {
        shifts_count_up(&state->n_unapplied);
        return;
    }
    held = &state->position[event->position - 1u];
    memset(held, 0, sizeof *held);
    held->number = event->position;
    held->pay_cents = event->pay_cents;
    memcpy(held->name, event->name, sizeof held->name);
}

static bool note_fits(const staff_note *event, ev_bytes tail) {
    return event->position != 0 && event->note_bytes <= SHIFTS_NOTE_BYTES && event->note_bytes <= tail.len;
}

static void store_note(shifts_roster *state, uint32_t index, const staff_note *event, ev_bytes tail) {
    shifts_note *held = &state->note[index];
    if (held->position == 0) shifts_count_up(&state->n_notes);
    memset(held, 0, sizeof *held);
    memcpy(held->event, event->event, STAFF_ID_BYTES);
    held->position = event->position;
    held->slot = event->slot;
    memcpy(held->text, tail.bytes, event->note_bytes);
}

void shifts_roster_on_note_set(shifts_roster *state, const ev_head *head, const staff_note *event, ev_bytes tail) {
    shifts_place place = {event->position, event->slot};
    uint32_t index;
    (void)head;
    if (!note_fits(event, tail)) {
        shifts_count_up(&state->n_unapplied);
        return;
    }
    if (event->note_bytes == 0 || tail.bytes[0] == 0) {
        shifts_drop_note(state, event->event, place);
        return;
    }
    index = shifts_note_at(state, event->event, place);
    if (index == SHIFTS_NOT_FOUND) index = shifts_free_note(state);
    if (index == SHIFTS_NOT_FOUND) {
        shifts_count_up(&state->n_unapplied);
        return;
    }
    store_note(state, index, event, tail);
}

void shifts_roster_on_rejected(shifts_roster *state, const ev_head *head, const staff_shift_refusal *event) {
    (void)head;
    (void)event;
    shifts_count_up(&state->n_rejected);
}

void shifts_roster_on_started(shifts_roster *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void shifts_roster_on_clock_tick(shifts_roster *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void shifts_roster_on_clock_wake(shifts_roster *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
