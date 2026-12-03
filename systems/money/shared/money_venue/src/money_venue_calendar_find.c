#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

uint32_t money_venue_calendar_find_event(const money_venue_calendar *calendar, const uint8_t *identity) {
    for (uint32_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *entry = &calendar->events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, MONEY_VENUE_ID_BYTES) == 0) return index;
    }
    return MONEY_VENUE_CALENDAR_NOT_FOUND;
}

bool money_venue_calendar_id_is_zero(const uint8_t *identity) {
    for (size_t index = 0; index < MONEY_VENUE_ID_BYTES; index++) {
        if (identity[index] != 0) return false;
    }
    return true;
}

bool money_venue_calendar_has_core(const money_venue_event *entry) {
    return entry->used != 0 && entry->core.brand != 0;
}

void money_venue_calendar_count_unapplied(money_venue_calendar *calendar) {
    if (calendar->n_rejected < UINT32_MAX) calendar->n_rejected++;
}

bool money_venue_calendar_text_fits(uint32_t bytes, uint32_t limit, ev_bytes tail) {
    return bytes <= limit && bytes <= tail.len;
}

void money_venue_calendar_copy_text(char *place, size_t cap, const unsigned char *text, uint32_t bytes) {
    memset(place, 0, cap);
    if (bytes > 0) memcpy(place, text, bytes < cap ? bytes : cap);
}
