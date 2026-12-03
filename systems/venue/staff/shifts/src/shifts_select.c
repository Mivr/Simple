#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

const shifts_position *shifts_position_of(const shifts_roster *roster, uint8_t number) {
    if (roster == NULL || number == 0 || number > SHIFTS_POSITIONS_CAP) return NULL;
    return roster->position[number - 1u].number == number ? &roster->position[number - 1u] : NULL;
}

uint8_t shifts_position_by_name(const shifts_roster *roster, core_str_t name) {
    if (roster == NULL || name.ptr == NULL) return 0;
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        const shifts_position *position = shifts_position_of(roster, number);
        if (position == NULL) continue;
        if (shifts_same_name((core_str_t){position->name, shifts_text_length(position->name, sizeof position->name)},
                             name)) {
            return number;
        }
    }
    return 0;
}

const shifts_series *shifts_defaults_of(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES]) {
    uint32_t index;
    if (roster == NULL || series == NULL) return NULL;
    index = shifts_series_at(roster, series);
    return index == SHIFTS_NOT_FOUND ? NULL : &roster->series[index];
}

static bool series_before(const shifts_series *left, const shifts_series *right) {
    if (left->since_utc != right->since_utc) return left->since_utc < right->since_utc;
    return memcmp(left->series, right->series, STAFF_ID_BYTES) < 0;
}

static void insert_series(const shifts_series *added, const shifts_series **out, size_t count, size_t cap) {
    size_t place = count < cap ? count : cap;
    while (place > 0 && series_before(added, out[place - 1u])) {
        if (place < cap) out[place] = out[place - 1u];
        place--;
    }
    if (place < cap) out[place] = added;
}

size_t shifts_default_series(const shifts_roster *roster, const shifts_series **out, size_t cap) {
    size_t count = 0;
    if (roster == NULL || (out == NULL && cap != 0)) return 0;
    for (uint32_t index = 0; index < SHIFTS_SERIES_CAP; index++) {
        if (roster->series[index].n_lines == 0) continue;
        if (cap != 0) insert_series(&roster->series[index], out, count, cap);
        count++;
    }
    return count;
}

bool shifts_store_full(const shifts_roster *roster) {
    return roster != NULL && roster->n_events >= SHIFTS_EVENTS_CAP;
}

core_str_t shifts_note_of(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], uint8_t position,
                          uint8_t slot) {
    core_str_t none = {NULL, 0};
    uint32_t index;
    if (roster == NULL || event == NULL) return none;
    index = shifts_note_at(roster, event, (shifts_place){position, slot});
    if (index == SHIFTS_NOT_FOUND) return none;
    return (core_str_t){roster->note[index].text, shifts_text_length(roster->note[index].text, SHIFTS_NOTE_BYTES)};
}

bool shifts_note_has_room(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], shifts_place place) {
    if (roster == NULL || event == NULL) return false;
    if (shifts_note_at(roster, event, place) != SHIFTS_NOT_FOUND) return true;
    return shifts_free_note(roster) != SHIFTS_NOT_FOUND;
}
