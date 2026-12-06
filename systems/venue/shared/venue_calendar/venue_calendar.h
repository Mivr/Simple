#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_VENUE_CALENDAR_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_VENUE_CALENDAR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    VENUE_CALENDAR_EVENTS_CAP = 512,
    VENUE_CALENDAR_BRANDS_CAP = 8,
    VENUE_CALENDAR_SERIES_CAP = 64,
    VENUE_CALENDAR_ID_BYTES = 16,
    VENUE_CALENDAR_TEXT = 56,
    VENUE_CALENDAR_BRAND_NAME = 28,
    VENUE_CALENDAR_BRAND_URL = 40,
    VENUE_CALENDAR_UTC_OFFSET_S = 7200,
    VENUE_CALENDAR_STATUS_PUBLISHED = 1
};

typedef struct venue_calendar_entry {
    calendar_event_set core;
    char name[VENUE_CALENDAR_TEXT];
    char slug[VENUE_CALENDAR_TEXT];
    uint8_t series[VENUE_CALENDAR_ID_BYTES];
    uint8_t used;
    uint8_t reserved[7];
} venue_calendar_entry;

typedef struct venue_calendar_brand {
    uint8_t brand;
    uint8_t reserved[3];
    char name[VENUE_CALENDAR_BRAND_NAME];
    char url_base[VENUE_CALENDAR_BRAND_URL];
} venue_calendar_brand;

typedef struct venue_calendar_series_entry {
    uint8_t series_id[VENUE_CALENDAR_ID_BYTES];
    char name[VENUE_CALENDAR_TEXT];
} venue_calendar_series_entry;

typedef struct venue_calendar_calendar {
    venue_calendar_entry events[VENUE_CALENDAR_EVENTS_CAP];
    venue_calendar_brand brands[VENUE_CALENDAR_BRANDS_CAP];
    venue_calendar_series_entry series[VENUE_CALENDAR_SERIES_CAP];
    uint32_t n_events;
    uint32_t n_series;
    uint32_t n_rejected;
    uint32_t reserved;
} venue_calendar_calendar;

typedef struct venue_calendar_state {
    venue_calendar_calendar calendar;
} venue_calendar_state;

typedef struct venue_calendar_span {
    int64_t from_utc;
    int64_t to_utc;
} venue_calendar_span;

typedef struct venue_calendar_filter {
    int64_t now_utc;
    uint8_t brand;
    uint8_t reserved[7];
} venue_calendar_filter;

_Static_assert(sizeof(venue_calendar_entry) == 176, "an event entry is 176 bytes");
_Static_assert(offsetof(venue_calendar_entry, series) == 152, "the series id follows the slug");
_Static_assert(sizeof(venue_calendar_brand) == 72, "a brand record is 72 bytes");
_Static_assert(sizeof(venue_calendar_series_entry) == 72, "a series record is 72 bytes");
_Static_assert(sizeof(venue_calendar_calendar) == 95312, "the calendar selector is 95,312 bytes");
_Static_assert(sizeof(venue_calendar_state) == sizeof(venue_calendar_calendar), "one selector, one state");
_Static_assert(VENUE_CALENDAR_BRANDS_CAP <= 8, "extra_brands has one bit per brand");

extern const ev_module venue_calendar_module;

const venue_calendar_entry *venue_calendar_event(const venue_calendar_calendar *calendar, const uint8_t identity[16]);
const venue_calendar_entry *venue_calendar_event_at(const venue_calendar_calendar *calendar, size_t index);
size_t venue_calendar_events_between(const venue_calendar_calendar *calendar, const venue_calendar_span *span,
                                     const venue_calendar_entry **out, size_t cap);
size_t venue_calendar_events_on_night(const venue_calendar_calendar *calendar, int32_t night,
                                      const venue_calendar_entry **out, size_t cap);
int32_t venue_calendar_event_night(const venue_calendar_entry *entry);
size_t venue_calendar_upcoming(const venue_calendar_calendar *calendar, const venue_calendar_filter *filter,
                               const venue_calendar_entry **out, size_t cap);
bool venue_calendar_event_series(const venue_calendar_calendar *calendar, const uint8_t identity[16], uint8_t series[16]);
const venue_calendar_series_entry *venue_calendar_series(const venue_calendar_calendar *calendar,
                                                         const uint8_t series[16]);
const venue_calendar_series_entry *venue_calendar_series_at(const venue_calendar_calendar *calendar, size_t index);
core_str_t venue_calendar_series_name(const venue_calendar_calendar *calendar, const uint8_t series[16]);
size_t venue_calendar_series_list(const venue_calendar_calendar *calendar, const venue_calendar_series_entry **out,
                                  size_t cap);
size_t venue_calendar_series_upcoming(const venue_calendar_calendar *calendar, const uint8_t series[16],
                                      int64_t now_utc);
const venue_calendar_brand *venue_calendar_brand_of(const venue_calendar_calendar *calendar, uint8_t brand);

#endif
