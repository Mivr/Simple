#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/calendar/calendar_ask/src/calendar_ask_glue.h"

static char calendar_ask_lower(char letter) {
    if (letter >= 'A' && letter <= 'Z') return (char)(letter - 'A' + 'a');
    return letter;
}

bool calendar_ask_same_letters(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0; index < left.len; index++) {
        if (calendar_ask_lower(left.ptr[index]) != calendar_ask_lower(right.ptr[index])) return false;
    }
    return true;
}

core_str_t calendar_ask_padded(const char *bytes, size_t capacity) {
    const char *terminator = memchr(bytes, 0, capacity);
    core_str_t text = {bytes, terminator == NULL ? capacity : (size_t)(terminator - bytes)};
    return text;
}

uint8_t calendar_ask_brand_named(const venue_calendar_calendar *calendar, core_str_t name) {
    for (uint8_t brand = 1; brand <= VENUE_CALENDAR_BRANDS_CAP; brand++) {
        const venue_calendar_brand *record = venue_calendar_brand_of(calendar, brand);
        if (record == NULL) continue;
        if (calendar_ask_same_letters(calendar_ask_padded(record->name, sizeof record->name), name)) return brand;
    }
    return 0;
}

static bool calendar_ask_listed(const venue_calendar_calendar *calendar, const venue_calendar_series_entry *record) {
    return venue_calendar_series(calendar, record->series_id) == record;
}

size_t calendar_ask_series_named(const venue_calendar_calendar *calendar, core_str_t name, uint8_t series[16]) {
    size_t found = 0;
    if (name.len == 0u) return 0;
    for (size_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        const venue_calendar_series_entry *record = &calendar->series[index];
        if (!calendar_ask_listed(calendar, record)) continue;
        if (!calendar_ask_same_letters(calendar_ask_padded(record->name, sizeof record->name), name)) continue;
        memcpy(series, record->series_id, VENUE_CALENDAR_ID_BYTES);
        found++;
    }
    return found;
}
