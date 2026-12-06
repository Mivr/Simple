#ifndef SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H
#define SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

enum { DESK_BITMAP_WORDS = 4, DESK_ROSTER_SYSTEMS = 16 };

typedef struct desk_book {
    uint64_t forwarded[DESK_BITMAP_WORDS];
    uint64_t answered[DESK_BITMAP_WORDS];
    uint32_t waiting;
    uint32_t reserved;
    uint64_t sent[256];
} desk_book;

typedef struct desk_roster {
    uint64_t presents[DESK_ROSTER_SYSTEMS];
} desk_roster;

typedef struct desk_state {
    desk_book book;
    desk_roster roster;
} desk_state;

_Static_assert(sizeof(desk_book) == 2120, "the book state is 2,120 bytes");
_Static_assert(sizeof(desk_roster) == 128, "the roster state is 128 bytes");

extern const ev_module desk_module;

#endif
