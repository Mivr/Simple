#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

uint32_t venue_calendar_find_event(const venue_calendar_calendar *calendar, const uint8_t *identity) {
    for (uint32_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *entry = &calendar->events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, VENUE_CALENDAR_ID_BYTES) == 0) return index;
    }
    return VENUE_CALENDAR_NOT_FOUND;
}

bool venue_calendar_id_is_zero(const uint8_t *identity) {
    for (size_t index = 0; index < VENUE_CALENDAR_ID_BYTES; index++) {
        if (identity[index] != 0) return false;
    }
    return true;
}

uint32_t venue_calendar_find_series(const venue_calendar_calendar *calendar, const uint8_t *identity) {
    if (venue_calendar_id_is_zero(identity)) return VENUE_CALENDAR_SERIES_NOT_FOUND;
    for (uint32_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        if (memcmp(calendar->series[index].series_id, identity, VENUE_CALENDAR_ID_BYTES) == 0) return index;
    }
    return VENUE_CALENDAR_SERIES_NOT_FOUND;
}

bool venue_calendar_has_core(const venue_calendar_entry *entry) {
    return entry->used != 0 && entry->core.brand != 0;
}

void venue_calendar_count_unapplied(venue_calendar_calendar *calendar) {
    if (calendar->rejected_count < UINT32_MAX) calendar->rejected_count++;
}

bool venue_calendar_text_fits(uint32_t bytes, uint32_t limit, ev_bytes tail) {
    return bytes <= limit && bytes <= tail.len;
}

void venue_calendar_copy_text(char *place, size_t cap, const unsigned char *text, uint32_t bytes) {
    memset(place, 0, cap);
    if (bytes > 0) memcpy(place, text, bytes < cap ? bytes : cap);
}
