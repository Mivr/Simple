#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

static bool brand_takes_part(const calendar_event_set *core, uint8_t brand) {
    if (brand == 0 || core->brand == brand) return true;
    return brand <= VENUE_CALENDAR_BRANDS_CAP && ((core->extra_brands >> (brand - 1u)) & 1u) != 0;
}

static bool is_listed(const venue_calendar_entry *entry, const venue_calendar_filter *filter) {
    return entry->used != 0 && entry->core.status == VENUE_CALENDAR_STATUS_PUBLISHED &&
           entry->core.end_utc >= filter->now_utc && brand_takes_part(&entry->core, filter->brand);
}

size_t venue_calendar_upcoming(const venue_calendar_calendar *calendar, const venue_calendar_filter *filter,
                               const venue_calendar_entry **out, size_t cap) {
    size_t count = 0;
    if (calendar == NULL || filter == NULL || out == NULL || cap == 0) return 0;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (is_listed(&calendar->events[index], filter)) {
            count = venue_calendar_insert_by_start(&calendar->events[index], out, count, cap);
        }
    }
    return count;
}

static bool is_upcoming_in(const venue_calendar_entry *entry, const uint8_t *series, int64_t now_utc) {
    return venue_calendar_has_core(entry) && entry->core.status == VENUE_CALENDAR_STATUS_PUBLISHED &&
           entry->core.end_utc >= now_utc && memcmp(entry->series, series, VENUE_CALENDAR_ID_BYTES) == 0;
}

size_t venue_calendar_series_upcoming(const venue_calendar_calendar *calendar, const uint8_t series[16],
                                      int64_t now_utc) {
    size_t count = 0;
    if (calendar == NULL || series == NULL || venue_calendar_id_is_zero(series)) return 0;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (is_upcoming_in(&calendar->events[index], series, now_utc)) count++;
    }
    return count;
}
