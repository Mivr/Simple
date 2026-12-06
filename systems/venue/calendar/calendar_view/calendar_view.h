#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_CALENDAR_VIEW_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_VIEW_CALENDAR_VIEW_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    CALENDAR_VIEW_SHAPE_HEAD = 1,
    CALENDAR_VIEW_SHAPE_LINE = 2,
    CALENDAR_VIEW_SHAPE_TEXT = 3,
    CALENDAR_VIEW_SHAPE_JSON = 4
};

enum {
    CALENDAR_VIEW_KEY_NAME = 1,
    CALENDAR_VIEW_KEY_NIGHT = 2,
    CALENDAR_VIEW_KEY_SPAN = 3,
    CALENDAR_VIEW_KEY_SERIES = 4,
    CALENDAR_VIEW_KEY_ID = 5,
    CALENDAR_VIEW_KEY_COUNT = 6,
    CALENDAR_VIEW_KEY_OFFSET = 7,
    CALENDAR_VIEW_KEY_UPCOMING = 8,
    CALENDAR_VIEW_KEY_TIME = 9,
    CALENDAR_VIEW_KEY_JSON = 10,
    CALENDAR_VIEW_KEY_TEXT = 11
};

enum { CALENDAR_VIEW_TOOL_UPCOMING = 0, CALENDAR_VIEW_TOOL_FIND = 1, CALENDAR_VIEW_TOOL_SERIES = 2 };

enum {
    CALENDAR_VIEW_TEXT_BUDGET = 24000,
    CALENDAR_VIEW_CLOSING_RESERVE = 96,
    CALENDAR_VIEW_SHOWN_MAX = 100,
    CALENDAR_VIEW_NIGHTS_MAX = 62,
    CALENDAR_VIEW_LIMIT_MAX = CALENDAR_LIMIT_MAX,
    CALENDAR_VIEW_EVENTS_CAP = VENUE_CALENDAR_EVENTS_CAP,
    CALENDAR_VIEW_SERIES_CAP = VENUE_CALENDAR_SERIES_CAP
};

typedef struct calendar_view_scratch {
    const venue_calendar_entry *events[CALENDAR_VIEW_EVENTS_CAP];
    const venue_calendar_series_entry *series[CALENDAR_VIEW_SERIES_CAP];
} calendar_view_scratch;

_Static_assert(sizeof(calendar_view_scratch) == 4608, "the view scratch is 4,608 bytes");
_Static_assert(CALENDAR_VIEW_TOOL_SERIES + 1 == CALENDAR_TOOLS, "one reply per tool row of calendar_table");

extern const ev_module calendar_view_module;

#endif
