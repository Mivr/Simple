#include <string.h>

#include "systems/venue/shared/venue_calendar/src/venue_calendar_part.h"

const venue_calendar_series_entry *venue_calendar_series(const venue_calendar_calendar *calendar,
                                                         const uint8_t series[16]) {
    uint32_t index;
    if (calendar == NULL || series == NULL) return NULL;
    index = venue_calendar_find_series(calendar, series);
    return index == VENUE_CALENDAR_SERIES_NOT_FOUND ? NULL : &calendar->series[index];
}

const venue_calendar_series_entry *venue_calendar_series_at(const venue_calendar_calendar *calendar, size_t index) {
    if (calendar == NULL || index >= VENUE_CALENDAR_SERIES_CAP) return NULL;
    return venue_calendar_id_is_zero(calendar->series[index].series_id) ? NULL : &calendar->series[index];
}

core_str_t venue_calendar_series_name(const venue_calendar_calendar *calendar, const uint8_t series[16]) {
    const venue_calendar_series_entry *entry = venue_calendar_series(calendar, series);
    core_str_t name = {NULL, 0};
    const char *terminator;
    if (entry == NULL) return name;
    terminator = memchr(entry->name, 0, sizeof entry->name);
    name.ptr = entry->name;
    name.len = terminator == NULL ? sizeof entry->name : (size_t)(terminator - entry->name);
    return name;
}

static bool comes_before(const venue_calendar_series_entry *left, const venue_calendar_series_entry *right) {
    int by_name = memcmp(left->name, right->name, sizeof left->name);
    if (by_name != 0) return by_name < 0;
    return memcmp(left->series_id, right->series_id, sizeof left->series_id) < 0;
}

static size_t insert_by_name(const venue_calendar_series_entry *entry, const venue_calendar_series_entry **out,
                             size_t count, size_t cap) {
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

size_t venue_calendar_series_list(const venue_calendar_calendar *calendar, const venue_calendar_series_entry **out,
                                  size_t cap) {
    size_t count = 0;
    if (calendar == NULL || out == NULL || cap == 0) return 0;
    for (size_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        if (!venue_calendar_id_is_zero(calendar->series[index].series_id)) {
            count = insert_by_name(&calendar->series[index], out, count, cap);
        }
    }
    return count;
}
