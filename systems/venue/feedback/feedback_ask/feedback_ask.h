#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_FEEDBACK_ASK_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_ASK_FEEDBACK_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

enum { FEEDBACK_ASK_ARENA_BYTES = 262144, FEEDBACK_ASK_TEXT_BYTES = 4096 };

typedef struct feedback_ask_scratch {
    _Alignas(16) unsigned char arena[FEEDBACK_ASK_ARENA_BYTES];
    char text[FEEDBACK_ASK_TEXT_BYTES];
} feedback_ask_scratch;

_Static_assert(sizeof(feedback_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(FEEDBACK_ASK_TEXT_BYTES <= FEEDBACK_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(FEEDBACK_TOOL_SET_REQUEST_STATUS + 1 == FEEDBACK_TOOLS, "one ask per tool row of feedback_table");

extern const ev_module feedback_ask_module;

#endif
