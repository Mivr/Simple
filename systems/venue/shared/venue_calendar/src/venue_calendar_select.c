#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

const venue_calendar_entry *venue_calendar_event(const venue_calendar_calendar *calendar, const uint8_t identity[16]) {
    uint32_t index;
    if (calendar == NULL || identity == NULL) return NULL;
    index = venue_calendar_find_event(calendar, identity);
    return index == VENUE_CALENDAR_NOT_FOUND ? NULL : &calendar->events[index];
}

const venue_calendar_entry *venue_calendar_event_at(const venue_calendar_calendar *calendar, size_t index) {
    if (calendar == NULL || index >= VENUE_CALENDAR_EVENTS_CAP) return NULL;
    return calendar->events[index].used != 0 ? &calendar->events[index] : NULL;
}

static int32_t last_night(const calendar_event_set *core, int32_t first) {
    if (core->end_utc <= core->start_utc) return first;
    return eutime_night(core->end_utc - 1, VENUE_CALENDAR_UTC_OFFSET_S);
}

static venue_calendar_span night_span_of(const calendar_event_set *core) {
    int32_t first = eutime_night(core->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    venue_calendar_span span;
    span.from_utc = eutime_night_start_utc(first, VENUE_CALENDAR_UTC_OFFSET_S);
    span.to_utc = eutime_night_start_utc(last_night(core, first) + 1, VENUE_CALENDAR_UTC_OFFSET_S);
    return span;
}

static bool overlaps(const venue_calendar_entry *entry, const venue_calendar_span *span) {
    venue_calendar_span own;
    if (!venue_calendar_has_core(entry)) return false;
    own = night_span_of(&entry->core);
    return own.from_utc < span->to_utc && own.to_utc > span->from_utc;
}

size_t venue_calendar_events_between(const venue_calendar_calendar *calendar, const venue_calendar_span *span,
                                     const venue_calendar_entry **out, size_t cap) {
    size_t count = 0;
    if (calendar == NULL || span == NULL || out == NULL || cap == 0 || span->from_utc >= span->to_utc) return 0;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (overlaps(&calendar->events[index], span)) {
            count = venue_calendar_insert_by_start(&calendar->events[index], out, count, cap);
        }
    }
    return count;
}

size_t venue_calendar_events_on_night(const venue_calendar_calendar *calendar, int32_t night,
                                      const venue_calendar_entry **out, size_t cap) {
    int32_t next = night < INT32_MAX ? night + 1 : night;
    venue_calendar_span span = {.from_utc = eutime_night_start_utc(night, VENUE_CALENDAR_UTC_OFFSET_S),
                                .to_utc = eutime_night_start_utc(next, VENUE_CALENDAR_UTC_OFFSET_S)};
    return venue_calendar_events_between(calendar, &span, out, cap);
}

int32_t venue_calendar_event_night(const venue_calendar_entry *entry) {
    if (entry == NULL || !venue_calendar_has_core(entry)) return INT32_MIN;
    return eutime_night(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

bool venue_calendar_event_series(const venue_calendar_calendar *calendar, const uint8_t identity[16], uint8_t series[16]) {
    const venue_calendar_entry *entry = venue_calendar_event(calendar, identity);
    if (series == NULL) return false;
    if (entry == NULL || venue_calendar_id_is_zero(entry->series)) {
        memset(series, 0, VENUE_CALENDAR_ID_BYTES);
        return false;
    }
    memcpy(series, entry->series, VENUE_CALENDAR_ID_BYTES);
    return true;
}

const venue_calendar_brand *venue_calendar_brand_of(const venue_calendar_calendar *calendar, uint8_t brand) {
    if (calendar == NULL || brand < 1 || brand > VENUE_CALENDAR_BRANDS_CAP) return NULL;
    return calendar->brands[brand - 1u].brand != 0 ? &calendar->brands[brand - 1u] : NULL;
}
