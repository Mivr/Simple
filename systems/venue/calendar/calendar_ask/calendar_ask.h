#ifndef SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_CALENDAR_ASK_H
#define SYSTEMS_VENUE_CALENDAR_CALENDAR_ASK_CALENDAR_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { CALENDAR_ASK_ARENA_BYTES = 262144, CALENDAR_ASK_TEXT_BYTES = 4096 };

enum { CALENDAR_ASK_UPCOMING = 0, CALENDAR_ASK_FIND = 1, CALENDAR_ASK_SERIES = 2 };

enum { CALENDAR_ASK_LIMIT_DEFAULT = 20, CALENDAR_ASK_LIMIT_LEAST = 1, CALENDAR_ASK_NIGHTS_MAX = 62 };

typedef struct calendar_ask_scratch {
    _Alignas(16) unsigned char arena[CALENDAR_ASK_ARENA_BYTES];
    char text[CALENDAR_ASK_TEXT_BYTES];
} calendar_ask_scratch;

_Static_assert(sizeof(calendar_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(CALENDAR_ASK_TEXT_BYTES <= CALENDAR_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(CALENDAR_ASK_SERIES + 1 == CALENDAR_TOOLS, "one ask per tool row of calendar_table");

extern const ev_module calendar_ask_module;

#endif
