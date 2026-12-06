#ifndef SYSTEMS_VENUE_STAFF_ASK_LABOUR_ASK_LABOUR_H
#define SYSTEMS_VENUE_STAFF_ASK_LABOUR_ASK_LABOUR_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/contracts/contracts.h"

enum {
    ASK_LABOUR_ARENA_BYTES = 262144,
    ASK_LABOUR_TEXT_BYTES = 4096,
    ASK_LABOUR_FIRST = 10,
    ASK_LABOUR_TOOLS = 7,
    ASK_LABOUR_FINDINGS_CAP = 512,
    ASK_LABOUR_ROWS_CAP = 256,
    ASK_LABOUR_OFFSET_MAX = 8192,
    ASK_LABOUR_MONTHS_MAX = 4,
    ASK_LABOUR_NIGHTS_MAX = 31,
    ASK_LABOUR_DEFAULT_NIGHTS = 7,
    ASK_LABOUR_PART_TIME_MINUTES_MAX = 465
};

typedef struct ask_labour_scratch {
    _Alignas(16) unsigned char arena[ASK_LABOUR_ARENA_BYTES];
    char text[ASK_LABOUR_TEXT_BYTES];
} ask_labour_scratch;

_Static_assert(sizeof(ask_labour_scratch) == 266240, "the ask scratch is Venue's 266,240 bytes");
_Static_assert(ASK_LABOUR_TEXT_BYTES <= STAFF_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(ASK_LABOUR_FIRST == STAFF_TOOL_LIST_CONTRACTS, "the labour tools follow the shift tools");
_Static_assert(ASK_LABOUR_FIRST + ASK_LABOUR_TOOLS == STAFF_TOOL_COUNT, "the labour tools are the last seven rows");
_Static_assert(ASK_LABOUR_ROWS_CAP == CONTRACTS_STAGING_CAP, "an approval carries the staging's 256 rows");
_Static_assert(ASK_LABOUR_ROWS_CAP == STAFF_SCHEDULE_ROWS_MAX, "the approval's tail holds 256 rows");

extern const ev_module ask_labour_module;

#endif
