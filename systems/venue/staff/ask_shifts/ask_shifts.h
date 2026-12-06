#ifndef SYSTEMS_VENUE_STAFF_ASK_SHIFTS_ASK_SHIFTS_H
#define SYSTEMS_VENUE_STAFF_ASK_SHIFTS_ASK_SHIFTS_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    ASK_SHIFTS_ARENA_BYTES = 253440,
    ASK_SHIFTS_TEXT_BYTES = 4096,
    ASK_SHIFTS_EVENTS_CAP = 128,
    ASK_SHIFTS_TOOLS = 10,
    ASK_SHIFTS_LABOUR_FIRST = 10,
    ASK_SHIFTS_RANGE_NIGHTS = 31,
    ASK_SHIFTS_SLOT_MAX = 255,
    ASK_SHIFTS_COUNT_MAX = 12,
    ASK_SHIFTS_NOTES_CAP = 512
};

typedef struct ask_shifts_scratch {
    _Alignas(16) unsigned char arena[ASK_SHIFTS_ARENA_BYTES];
    char text[ASK_SHIFTS_TEXT_BYTES];
    shifts_event events[ASK_SHIFTS_EVENTS_CAP];
    shifts_shift view[SHIFTS_PER_EVENT];
} ask_shifts_scratch;

_Static_assert(sizeof(ask_shifts_scratch) == 266240, "the ask scratch is Venue's 266,240 bytes");
_Static_assert(ASK_SHIFTS_TEXT_BYTES <= STAFF_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(ASK_SHIFTS_TOOLS == STAFF_TOOL_SET_POSITION + 1, "the shift tools are the first ten rows");
_Static_assert(ASK_SHIFTS_LABOUR_FIRST == STAFF_TOOL_LIST_CONTRACTS, "the labour tools follow the shift tools");
_Static_assert(ASK_SHIFTS_EVENTS_CAP == 2 * SHIFTS_RANGE_CAP, "a night lists as many events as the old tool held");
_Static_assert(ASK_SHIFTS_NOTES_CAP == SHIFTS_NOTES_CAP, "the note store text names 512 notes");

extern const ev_module ask_shifts_module;

#endif
