#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_VIEW_RESERVATIONS_VIEW_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_VIEW_RESERVATIONS_VIEW_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    RESERVATIONS_VIEW_SHAPE_HEAD = 1,
    RESERVATIONS_VIEW_SHAPE_LINE = 2,
    RESERVATIONS_VIEW_SHAPE_FIELD = 3,
    RESERVATIONS_VIEW_SHAPE_TEXT = 4
};

enum {
    RESERVATIONS_VIEW_KEY_RESERVATION = 1,
    RESERVATIONS_VIEW_KEY_EVENT = 2,
    RESERVATIONS_VIEW_KEY_EVENT_NAME = 3,
    RESERVATIONS_VIEW_KEY_TABLE = 4,
    RESERVATIONS_VIEW_KEY_PARTY = 5,
    RESERVATIONS_VIEW_KEY_ARRIVAL = 6,
    RESERVATIONS_VIEW_KEY_NAME = 7,
    RESERVATIONS_VIEW_KEY_PHONE = 8,
    RESERVATIONS_VIEW_KEY_EMAIL = 9,
    RESERVATIONS_VIEW_KEY_LANGUAGE = 10,
    RESERVATIONS_VIEW_KEY_NOTES = 11,
    RESERVATIONS_VIEW_KEY_TIME = 12,
    RESERVATIONS_VIEW_KEY_REASON = 13,
    RESERVATIONS_VIEW_KEY_CHANGE = 14,
    RESERVATIONS_VIEW_KEY_PERSON = 15,
    RESERVATIONS_VIEW_KEY_COUNT = 16,
    RESERVATIONS_VIEW_KEY_OFFSET = 17,
    RESERVATIONS_VIEW_KEY_NIGHT = 18,
    RESERVATIONS_VIEW_KEY_CODE = 19,
    RESERVATIONS_VIEW_KEY_TEXT = 20
};

enum {
    RESERVATIONS_VIEW_LIST_CAP = 64,
    RESERVATIONS_VIEW_HISTORY_CAP = 32,
    RESERVATIONS_VIEW_EVENTS_CAP = 8,
    RESERVATIONS_VIEW_VIEWS_CAP = RESV_RECORDS_CAP + RESV_ENTRIES_CAP,
    RESERVATIONS_VIEW_TEXT_BUDGET = 24000,
    RESERVATIONS_VIEW_CLOSING_RESERVE = 200
};

typedef struct reservations_view_scratch {
    resv_view_row views[RESERVATIONS_VIEW_VIEWS_CAP];
    const venue_calendar_entry *events[RESERVATIONS_VIEW_EVENTS_CAP];
    const resv_entry *history[RESV_ENTRIES_CAP];
} reservations_view_scratch;

_Static_assert(sizeof(reservations_view_scratch) == 223296, "the view scratch is 223,296 bytes");

extern const ev_module reservations_view_module;

#endif
