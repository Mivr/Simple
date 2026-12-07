#ifndef SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_VIEW_SHIFTS_H
#define SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_VIEW_SHIFTS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { VIEW_SHIFTS_SHAPE_HEAD = 1, VIEW_SHIFTS_SHAPE_LINE = 2, VIEW_SHIFTS_SHAPE_TEXT = 3 };

enum {
    VIEW_SHIFTS_KEY_NAME = 1,
    VIEW_SHIFTS_KEY_NUMBER = 2,
    VIEW_SHIFTS_KEY_NOTE = 3,
    VIEW_SHIFTS_KEY_TIME = 4,
    VIEW_SHIFTS_KEY_DAY = 5,
    VIEW_SHIFTS_KEY_ID = 6,
    VIEW_SHIFTS_KEY_MONEY = 7,
    VIEW_SHIFTS_KEY_COUNT = 8,
    VIEW_SHIFTS_KEY_TEXT = 9
};

enum {
    VIEW_SHIFTS_TOOLS = STAFF_TOOL_SET_POSITION + 1,
    VIEW_SHIFTS_TEXT_BUDGET = 24000,
    VIEW_SHIFTS_TRAILER_RESERVE = 256,
    VIEW_SHIFTS_EVENTS_CAP = 128,
    VIEW_SHIFTS_MINE_CAP = SHIFTS_EVENTS_CAP,
    VIEW_SHIFTS_FOUND_CAP = SHIFTS_RANGE_CAP,
    VIEW_SHIFTS_RANGE_NIGHTS = 31,
    VIEW_SHIFTS_DEFAULT_NIGHTS = 7,
    VIEW_SHIFTS_FOLLOW_DAYS = 366,
    VIEW_SHIFTS_CANCELLED = 3,
    VIEW_SHIFTS_NIGHT_MAX = 84005
};

typedef struct view_shifts_scratch {
    shifts_event events[VIEW_SHIFTS_EVENTS_CAP];
    shifts_person_shift mine[VIEW_SHIFTS_MINE_CAP];
    shifts_shift view[SHIFTS_PER_EVENT];
    const shifts_series *series[SHIFTS_SERIES_CAP];
    const venue_calendar_entry *found[VIEW_SHIFTS_FOUND_CAP];
    uint32_t first;
    uint32_t second;
    uint8_t second_started;
    uint8_t reserved[7];
} view_shifts_scratch;

extern const ev_module view_shifts_module;

#endif
