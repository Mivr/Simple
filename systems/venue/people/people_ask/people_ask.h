#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_ASK_PEOPLE_ASK_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_ASK_PEOPLE_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { PEOPLE_ASK_ARENA_BYTES = 262144, PEOPLE_ASK_TEXT_BYTES = 4096 };

typedef struct people_ask_scratch {
    _Alignas(16) unsigned char arena[PEOPLE_ASK_ARENA_BYTES];
    char text[PEOPLE_ASK_TEXT_BYTES];
} people_ask_scratch;

_Static_assert(sizeof(people_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(PEOPLE_ASK_TEXT_BYTES <= PEOPLE_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(PEOPLE_NAME_MAX + PEOPLE_EMAIL_MAX <= PEOPLE_TEXT_MAX, "a name and an email fit one request's tail");

extern const ev_module people_ask_module;

#endif
