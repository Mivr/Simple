#ifndef SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H
#define SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

enum { DESK_BITMAP_WORDS = 4, DESK_ROSTER_SYSTEMS = 16 };

typedef struct {
    uint64_t seen[DESK_BITMAP_WORDS];
    uint64_t answered[DESK_BITMAP_WORDS];
    uint32_t waiting;
    uint32_t reserved;
} desk_book;

typedef struct {
    uint64_t presents[DESK_ROSTER_SYSTEMS];
} desk_roster;

typedef struct {
    desk_book book;
    desk_roster roster;
} desk_state;

_Static_assert(sizeof(desk_book) == 72, "the book state is 72 bytes");
_Static_assert(sizeof(desk_roster) == 128, "the roster state is 128 bytes");

extern const ev_module desk_module;

#endif
