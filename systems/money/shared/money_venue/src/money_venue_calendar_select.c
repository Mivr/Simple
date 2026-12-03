#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_venue/src/money_venue_part.h"

const money_venue_event *money_venue_event_of(const money_venue_venue *state, const uint8_t identity[16]) {
    uint32_t index;
    if (state == NULL || identity == NULL) return NULL;
    index = money_venue_calendar_find_event(&state->calendar, identity);
    return index == MONEY_VENUE_CALENDAR_NOT_FOUND ? NULL : &state->calendar.events[index];
}

const money_venue_event *money_venue_event_at(const money_venue_venue *state, size_t index) {
    if (state == NULL || index >= MONEY_VENUE_EVENTS_CAP) return NULL;
    return state->calendar.events[index].used != 0 ? &state->calendar.events[index] : NULL;
}

static int32_t last_night(const calendar_event_set *core, int32_t first) {
    if (core->end_utc <= core->start_utc) return first;
    return eutime_night(core->end_utc - 1, MONEY_VENUE_UTC_OFFSET_S);
}

static money_venue_span night_span_of(const calendar_event_set *core) {
    int32_t first = eutime_night(core->start_utc, MONEY_VENUE_UTC_OFFSET_S);
    money_venue_span span;
    span.from_utc = eutime_night_start_utc(first, MONEY_VENUE_UTC_OFFSET_S);
    span.to_utc = eutime_night_start_utc(last_night(core, first) + 1, MONEY_VENUE_UTC_OFFSET_S);
    return span;
}

static bool overlaps(const money_venue_event *entry, const money_venue_span *span) {
    money_venue_span own;
    if (!money_venue_calendar_has_core(entry)) return false;
    own = night_span_of(&entry->core);
    return own.from_utc < span->to_utc && own.to_utc > span->from_utc;
}

size_t money_venue_calendar_between(const money_venue_calendar *calendar, const money_venue_span *span,
                                    const money_venue_event **out, size_t cap) {
    size_t count = 0;
    if (calendar == NULL || span == NULL || out == NULL || cap == 0 || span->from_utc >= span->to_utc) return 0;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        if (overlaps(&calendar->events[index], span)) {
            count = money_venue_calendar_insert_by_start(&calendar->events[index], out, count, cap);
        }
    }
    return count;
}

size_t money_venue_events_between(const money_venue_venue *state, const money_venue_span *span,
                                  const money_venue_event **out, size_t cap) {
    if (state == NULL) return 0;
    return money_venue_calendar_between(&state->calendar, span, out, cap);
}

int32_t money_venue_event_night(const money_venue_event *entry) {
    if (entry == NULL || !money_venue_calendar_has_core(entry)) return INT32_MIN;
    return eutime_night(entry->core.start_utc, MONEY_VENUE_UTC_OFFSET_S);
}

bool money_venue_event_series(const money_venue_venue *state, const uint8_t identity[16], uint8_t series[16]) {
    const money_venue_event *entry = money_venue_event_of(state, identity);
    if (series == NULL) return false;
    if (entry == NULL || money_venue_calendar_id_is_zero(entry->series)) {
        memset(series, 0, MONEY_VENUE_ID_BYTES);
        return false;
    }
    memcpy(series, entry->series, MONEY_VENUE_ID_BYTES);
    return true;
}
