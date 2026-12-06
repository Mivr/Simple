#ifndef SYSTEMS_VENUE_STAFF_VIEW_RECORDS_VIEW_RECORDS_H
#define SYSTEMS_VENUE_STAFF_VIEW_RECORDS_VIEW_RECORDS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { VIEW_RECORDS_SHAPE_HEAD = 1, VIEW_RECORDS_SHAPE_LINE = 2, VIEW_RECORDS_SHAPE_TEXT = 3 };

enum {
    VIEW_RECORDS_KEY_NAME = 1,
    VIEW_RECORDS_KEY_NUMBER = 2,
    VIEW_RECORDS_KEY_TIME = 3,
    VIEW_RECORDS_KEY_DAY = 4,
    VIEW_RECORDS_KEY_COUNT = 5,
    VIEW_RECORDS_KEY_TEXT = 6
};

enum {
    VIEW_RECORDS_TOOLS = STAFF_TOOL_EXPORT_SCHEDULE + 1,
    VIEW_RECORDS_TEXT_BUDGET = 24000,
    VIEW_RECORDS_NOT_SHOWN_RESERVE = 128,
    VIEW_RECORDS_FINDINGS_CAP = 512,
    VIEW_RECORDS_MINE_CAP = SHIFTS_EVENTS_CAP,
    VIEW_RECORDS_NIGHT_MAX = 84005,
    VIEW_RECORDS_RULES = 16,
    VIEW_RECORDS_ARG_NAME_SHOWN = 64
};

typedef struct view_records_scratch {
    contracts_finding findings[VIEW_RECORDS_FINDINGS_CAP];
    shifts_person_shift mine[VIEW_RECORDS_MINE_CAP];
    uint16_t order[VIEW_RECORDS_MINE_CAP];
} view_records_scratch;

extern const ev_module view_records_module;

#endif
