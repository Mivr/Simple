#ifndef SYSTEMS_VENUE_STAFF_SHIFTS_TESTS_SHIFTS_CALENDAR_H
#define SYSTEMS_VENUE_STAFF_SHIFTS_TESTS_SHIFTS_CALENDAR_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { SHIFTS_CALENDAR_ENTRIES = 3, SHIFTS_CALENDAR_BASE_CAP = 128 };

typedef struct shifts_calendar_foreign {
    const ev_entry *entries[SHIFTS_CALENDAR_BASE_CAP + SHIFTS_CALENDAR_ENTRIES];
    ev_catalog catalog;
    uint16_t event_set;
    uint16_t event_series_set;
    uint16_t event_removed;
} shifts_calendar_foreign;

bool shifts_calendar_foreign_open(shifts_calendar_foreign *foreign, const ev_catalog *base);

#endif
