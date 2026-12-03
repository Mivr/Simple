#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static bool comes_before(const money_venue_event *left, const money_venue_event *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, MONEY_VENUE_ID_BYTES) < 0;
}

size_t money_venue_calendar_insert_by_start(const money_venue_event *entry, const money_venue_event **out, size_t count,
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
