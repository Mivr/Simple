#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

static bool comes_before(const venue_calendar_entry *left, const venue_calendar_entry *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, VENUE_CALENDAR_ID_BYTES) < 0;
}

size_t venue_calendar_insert_by_start(const venue_calendar_entry *entry, const venue_calendar_entry **out, size_t count,
                                      size_t cap) {
    size_t place;
    if (count == cap && !comes_before(entry, out[count - 1u])) return count;
    place = count < cap ? count++ : count - 1u;
    while (place > 0 && comes_before(entry, out[place - 1u])) {
        out[place] = out[place - 1u];
        place--;
    }
    out[place] = entry;
    return count;
}
