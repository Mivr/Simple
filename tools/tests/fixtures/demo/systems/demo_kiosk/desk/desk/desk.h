#ifndef SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H
#define SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

typedef struct desk_book {
    uint64_t seen[4];
    uint64_t answered[4];
    uint32_t waiting;
    uint32_t reserved;
} desk_book;

typedef struct desk_roster {
    uint64_t presents[16];
} desk_roster;

typedef struct desk_state {
    desk_book book;
    desk_roster roster;
} desk_state;

extern const ev_module desk_module;

#endif
