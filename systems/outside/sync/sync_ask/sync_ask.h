#ifndef SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_SYNC_ASK_H
#define SYSTEMS_OUTSIDE_SYNC_SYNC_ASK_SYNC_ASK_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

enum { SYNC_ASK_ARENA_BYTES = 262144, SYNC_ASK_TEXT_BYTES = SYNC_ANSWERED_TEXT_MAX, SYNC_ASK_SYSTEMS = 4 };

typedef struct sync_ask_scratch {
    _Alignas(16) unsigned char arena[SYNC_ASK_ARENA_BYTES];
    char text[SYNC_ASK_TEXT_BYTES];
} sync_ask_scratch;

_Static_assert(sizeof(sync_ask_scratch) == 262400, "the ask scratch is 262,400 bytes");
_Static_assert(SYNC_ASK_TEXT_BYTES <= SYNC_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");

extern const ev_module sync_ask_module;

#endif
