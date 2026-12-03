#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

bool shifts_same_id(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, STAFF_ID_BYTES) == 0;
}

bool shifts_reader_ok(const shifts_reader *reader) {
    return reader != NULL && reader->roster != NULL && reader->calendar != NULL;
}

bool shifts_known_event(const venue_calendar_entry *entry) {
    return entry != NULL && entry->core.brand != 0;
}

uint32_t shifts_entry_at(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES]) {
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &roster->event[index];
        if (entry->state != SHIFTS_ENTRY_FREE && shifts_same_id(entry->identity, identity)) return index;
    }
    return SHIFTS_NOT_FOUND;
}

const shifts_entry *shifts_entry_of(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES]) {
    uint32_t index = shifts_entry_at(roster, identity);
    return index == SHIFTS_NOT_FOUND ? NULL : &roster->event[index];
}

uint32_t shifts_free_entry(const shifts_roster *roster) {
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        if (roster->event[index].state == SHIFTS_ENTRY_FREE) return index;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_free_note(const shifts_roster *roster) {
    for (uint32_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        if (roster->note[index].position == 0) return index;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_free_series(const shifts_roster *roster) {
    for (uint32_t index = 0; index < SHIFTS_SERIES_CAP; index++) {
        if (roster->series[index].n_lines == 0) return index;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_series_at(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES]) {
    for (uint32_t index = 0; index < SHIFTS_SERIES_CAP; index++) {
        const shifts_series *held = &roster->series[index];
        if (held->n_lines != 0 && shifts_same_id(held->series, series)) return index;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_note_at(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], shifts_place place) {
    for (uint32_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        const shifts_note *note = &roster->note[index];
        if (place.position == 0 || note->position != place.position || note->slot != place.slot) continue;
        if (shifts_same_id(note->event, event)) return index;
    }
    return SHIFTS_NOT_FOUND;
}

uint32_t shifts_row_index(const shifts_entry *entry, shifts_place place) {
    if (entry == NULL) return SHIFTS_NOT_FOUND;
    for (uint32_t index = 0; index < entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (entry->row[index].position == place.position && entry->row[index].slot == place.slot) return index;
    }
    return SHIFTS_NOT_FOUND;
}

int32_t shifts_position_pay(const shifts_roster *roster, uint8_t number) {
    const shifts_position *position = shifts_position_of(roster, number);
    return position == NULL ? SHIFTS_NO_PAY : position->pay_cents;
}

const shifts_series *shifts_applying(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES],
                                     int64_t start_utc) {
    uint32_t index = shifts_series_at(roster, series);
    if (index == SHIFTS_NOT_FOUND || start_utc < roster->series[index].since_utc) return NULL;
    return &roster->series[index];
}

const shifts_line *shifts_find_head(const shifts_series *defaults, shifts_place place) {
    unsigned seen = 0;
    for (unsigned index = 0; index < defaults->n_lines && index < SHIFTS_LINES_CAP; index++) {
        const shifts_line *line = &defaults->line[index];
        if (line->position != place.position) continue;
        if (place.slot > seen && place.slot <= seen + line->count) return line;
        seen += line->count;
    }
    return NULL;
}

static unsigned earlier_heads_of(const shifts_series *defaults, unsigned upto, uint8_t position) {
    unsigned seen = 0;
    for (unsigned index = 0; index < upto; index++) {
        if (defaults->line[index].position == position) seen += defaults->line[index].count;
    }
    return seen;
}

bool shifts_head_at(const shifts_series *defaults, uint8_t head, shifts_item *result) {
    unsigned first = 0;
    for (unsigned index = 0; index < defaults->n_lines && index < SHIFTS_LINES_CAP; index++) {
        const shifts_line *line = &defaults->line[index];
        if (head < first + line->count) {
            memset(result, 0, sizeof *result);
            result->position = line->position;
            result->slot = (uint8_t)(1u + earlier_heads_of(defaults, index, line->position) + (head - first));
            result->start_offset = line->start_offset;
            result->end_offset = line->end_offset;
            return true;
        }
        first += line->count;
    }
    return false;
}
