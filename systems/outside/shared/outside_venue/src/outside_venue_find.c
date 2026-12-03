#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

bool outside_venue_same_id(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, OUTSIDE_VENUE_ID_BYTES) == 0;
}

bool outside_venue_id_is_zero(const uint8_t *identity) {
    for (size_t index = 0; index < OUTSIDE_VENUE_ID_BYTES; index++) {
        if (identity[index] != 0) return false;
    }
    return true;
}

void outside_venue_count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

uint32_t outside_venue_find_event(const outside_venue_calendar *calendar, const uint8_t *identity) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_EVENTS_CAP; index++) {
        const outside_venue_event *entry = &calendar->events[index];
        if (entry->used != 0 && outside_venue_same_id(entry->core.event_id, identity)) return index;
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

uint32_t outside_venue_find_series(const outside_venue_calendar *calendar, const uint8_t *identity) {
    if (outside_venue_id_is_zero(identity)) return OUTSIDE_VENUE_NOT_FOUND;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_SERIES_CAP; index++) {
        if (outside_venue_same_id(calendar->series[index].series_id, identity)) return index;
    }
    return OUTSIDE_VENUE_NOT_FOUND;
}

bool outside_venue_has_core(const outside_venue_event *entry) {
    return entry->used != 0 && entry->core.brand != 0;
}

bool outside_venue_text_fits(uint32_t bytes, uint32_t limit, ev_bytes tail) {
    return bytes <= limit && bytes <= tail.len;
}

void outside_venue_copy_text(char *place, size_t cap, const unsigned char *text, uint32_t bytes) {
    memset(place, 0, cap);
    if (bytes > 0) memcpy(place, text, bytes < cap ? bytes : cap);
}

int64_t outside_venue_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / OUTSIDE_VENUE_MICROSECONDS;
}
