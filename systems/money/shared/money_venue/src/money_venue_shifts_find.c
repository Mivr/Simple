#include <stdbool.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

bool money_venue_shifts_same_id(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, MONEY_VENUE_ID_BYTES) == 0;
}

bool money_venue_shifts_known_event(const money_venue_event *entry) {
    return entry != NULL && entry->core.brand != 0;
}

uint32_t money_venue_shifts_entry_at(const money_venue_roster *roster, const uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        const money_venue_held *entry = &roster->event[index];
        if (entry->state != MONEY_VENUE_ENTRY_FREE && money_venue_shifts_same_id(entry->identity, identity)) return index;
    }
    return MONEY_VENUE_NOT_FOUND;
}

const money_venue_held *money_venue_shifts_entry_of(const money_venue_roster *roster, const uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    uint32_t index = money_venue_shifts_entry_at(roster, identity);
    return index == MONEY_VENUE_NOT_FOUND ? NULL : &roster->event[index];
}

uint32_t money_venue_shifts_free_entry(const money_venue_roster *roster) {
    for (uint32_t index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        if (roster->event[index].state == MONEY_VENUE_ENTRY_FREE) return index;
    }
    return MONEY_VENUE_NOT_FOUND;
}

uint32_t money_venue_shifts_free_series(const money_venue_roster *roster) {
    for (uint32_t index = 0; index < MONEY_VENUE_SERIES_CAP; index++) {
        if (roster->series[index].n_lines == 0) return index;
    }
    return MONEY_VENUE_NOT_FOUND;
}

uint32_t money_venue_shifts_series_at(const money_venue_roster *roster, const uint8_t series[MONEY_VENUE_ID_BYTES]) {
    for (uint32_t index = 0; index < MONEY_VENUE_SERIES_CAP; index++) {
        const money_venue_defaults *held = &roster->series[index];
        if (held->n_lines != 0 && money_venue_shifts_same_id(held->series, series)) return index;
    }
    return MONEY_VENUE_NOT_FOUND;
}

uint32_t money_venue_shifts_row_index(const money_venue_held *entry, money_venue_shifts_place place) {
    if (entry == NULL) return MONEY_VENUE_NOT_FOUND;
    for (uint32_t index = 0; index < entry->n_rows && index < MONEY_VENUE_PER_EVENT; index++) {
        if (entry->row[index].position == place.position && entry->row[index].slot == place.slot) return index;
    }
    return MONEY_VENUE_NOT_FOUND;
}

const money_venue_defaults *money_venue_shifts_applying(const money_venue_roster *roster, const uint8_t series[MONEY_VENUE_ID_BYTES],
                                     int64_t start_utc) {
    uint32_t index = money_venue_shifts_series_at(roster, series);
    if (index == MONEY_VENUE_NOT_FOUND || start_utc < roster->series[index].since_utc) return NULL;
    return &roster->series[index];
}

const money_venue_line *money_venue_shifts_find_head(const money_venue_defaults *defaults, money_venue_shifts_place place) {
    unsigned seen = 0;
    for (unsigned index = 0; index < defaults->n_lines && index < MONEY_VENUE_LINES_CAP; index++) {
        const money_venue_line *line = &defaults->line[index];
        if (line->position != place.position) continue;
        if (place.slot > seen && place.slot <= seen + line->count) return line;
        seen += line->count;
    }
    return NULL;
}

static unsigned earlier_heads_of(const money_venue_defaults *defaults, unsigned upto, uint8_t position) {
    unsigned seen = 0;
    for (unsigned index = 0; index < upto; index++) {
        if (defaults->line[index].position == position) seen += defaults->line[index].count;
    }
    return seen;
}

bool money_venue_shifts_head_at(const money_venue_defaults *defaults, uint8_t head, money_venue_shifts_item *result) {
    unsigned first = 0;
    for (unsigned index = 0; index < defaults->n_lines && index < MONEY_VENUE_LINES_CAP; index++) {
        const money_venue_line *line = &defaults->line[index];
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
