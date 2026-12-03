#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

static bool comes_before(const outside_venue_event *left, const outside_venue_event *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc;
    return memcmp(left->core.event_id, right->core.event_id, OUTSIDE_VENUE_ID_BYTES) < 0;
}

size_t outside_venue_insert_by_start(const outside_venue_event *entry, const outside_venue_event **out, size_t count,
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

static outside_venue_span night_span_of(const calendar_event_set *core) {
    int32_t first = eutime_night(core->start_utc, OUTSIDE_VENUE_UTC_OFFSET_S);
    int32_t last = first;
    outside_venue_span span;
    if (core->end_utc > core->start_utc) last = eutime_night(core->end_utc - 1, OUTSIDE_VENUE_UTC_OFFSET_S);
    span.from_utc = eutime_night_start_utc(first, OUTSIDE_VENUE_UTC_OFFSET_S);
    span.to_utc = eutime_night_start_utc(last + 1, OUTSIDE_VENUE_UTC_OFFSET_S);
    return span;
}

static bool overlaps(const outside_venue_event *entry, const outside_venue_span *span) {
    outside_venue_span own;
    if (!outside_venue_has_core(entry)) return false;
    own = night_span_of(&entry->core);
    return own.from_utc < span->to_utc && own.to_utc > span->from_utc;
}

size_t outside_venue_events_between(const outside_venue_venue *state, const outside_venue_span *span,
                                    const outside_venue_event **out, size_t cap) {
    size_t count = 0;
    if (state == NULL || span == NULL || out == NULL || cap == 0 || span->from_utc >= span->to_utc) return 0;
    for (size_t index = 0; index < OUTSIDE_VENUE_EVENTS_CAP; index++) {
        const outside_venue_event *entry = &state->calendar.events[index];
        if (overlaps(entry, span)) count = outside_venue_insert_by_start(entry, out, count, cap);
    }
    return count;
}

const outside_venue_event *outside_venue_event_of(const outside_venue_venue *state, const uint8_t identity[16]) {
    uint32_t index;
    if (state == NULL || identity == NULL) return NULL;
    index = outside_venue_find_event(&state->calendar, identity);
    return index == OUTSIDE_VENUE_NOT_FOUND ? NULL : &state->calendar.events[index];
}

const outside_venue_event *outside_venue_event_at(const outside_venue_venue *state, size_t index) {
    if (state == NULL || index >= OUTSIDE_VENUE_EVENTS_CAP) return NULL;
    return state->calendar.events[index].used != 0 ? &state->calendar.events[index] : NULL;
}
