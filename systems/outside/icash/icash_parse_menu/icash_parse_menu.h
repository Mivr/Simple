#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_ICASH_PARSE_MENU_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_ICASH_PARSE_MENU_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/icash/catalog/icash_catalog.h"

enum {
    ICASH_PARSE_MENU_GOS = 4,
    ICASH_PARSE_MENU_EMITS_MAX = 64,
    ICASH_PARSE_MENU_SLICES_MAX = 13,
    ICASH_PARSE_MENU_PAGE_ROWS = 100,
    ICASH_PARSE_MENU_GROUP_ID_MAX = 0x7FFFFFFF,
    ICASH_PARSE_MENU_STRING_BYTES = 4096,
    ICASH_PARSE_MENU_JSON_DEPTH = 16,
    ICASH_PARSE_MENU_GROUPS_PUT_CAP = 400,
    ICASH_PARSE_MENU_STATUS_TEXT_MAX = 8,
    ICASH_PARSE_MENU_PLAIN_STATUS = 0,
    ICASH_PARSE_MENU_PLAIN_MESSAGE = 1,
    ICASH_PARSE_MENU_PLAIN_RULES = 2,
    ICASH_PARSE_MENU_SCRATCH_BYTES = 8192
};

enum {
    ICASH_PARSE_MENU_DRIVER_ANSWERED = 0,
    ICASH_PARSE_MENU_DRIVER_UNREACHABLE = 1,
    ICASH_PARSE_MENU_DRIVER_TLS = 2,
    ICASH_PARSE_MENU_DRIVER_TIMEOUT = 3,
    ICASH_PARSE_MENU_DRIVER_TOO_LARGE = 4,
    ICASH_PARSE_MENU_DRIVER_BAD_ANSWER = 5,
    ICASH_PARSE_MENU_DRIVER_NO_SECRET = 6,
    ICASH_PARSE_MENU_DRIVER_BUSY = 7,
    ICASH_PARSE_MENU_DRIVER_NO_ROOM = 8,
    ICASH_PARSE_MENU_DRIVER_AGAIN = 9
};

typedef struct icash_parse_menu_go {
    uint64_t go_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t used;
    uint8_t taken;
    uint8_t arg[ICASH_ARG_BYTES];
} icash_parse_menu_go;

typedef struct icash_parse_menu_range {
    uint64_t low_seq;
    uint64_t high_seq;
    uint16_t operation;
    uint8_t used;
    uint8_t again;
    uint32_t reserved;
    uint8_t arg[ICASH_ARG_BYTES];
} icash_parse_menu_range;

typedef struct icash_parse_menu_walk {
    uint64_t go_seq;
    uint32_t call;
    uint32_t offset;
    uint32_t rows;
    uint32_t slices;
    uint16_t operation;
    uint8_t open;
    uint8_t phase;
    uint32_t reserved;
    uint8_t hash[ICASH_HASH_BYTES];
    uint8_t arg[ICASH_ARG_BYTES];
    uint8_t done[ICASH_DONE_BYTES];
} icash_parse_menu_walk;

typedef struct icash_parse_menu_menu {
    icash_parse_menu_go gos[ICASH_PARSE_MENU_GOS];
    uint32_t go_next;
    uint32_t wake_s;
    icash_parse_menu_walk walk;
    icash_parse_menu_range current;
    icash_parse_menu_range last;
    uint32_t tick_at_s;
    uint32_t tick_reserved;
} icash_parse_menu_menu;

typedef struct icash_parse_menu_state {
    icash_parse_menu_menu menu;
} icash_parse_menu_state;

typedef struct icash_parse_menu_scratch {
    _Alignas(16) unsigned char bytes[ICASH_PARSE_MENU_SCRATCH_BYTES];
} icash_parse_menu_scratch;

_Static_assert(sizeof(icash_parse_menu_go) == 72, "a go of the table is 72 bytes");
_Static_assert(sizeof(icash_parse_menu_range) == 80, "a range of puts is 80 bytes");
_Static_assert(sizeof(icash_parse_menu_walk) == 168, "the walk is 168 bytes");
_Static_assert(offsetof(icash_parse_menu_menu, walk) == 296, "the walk follows the table of gos");
_Static_assert(sizeof(icash_parse_menu_menu) == 632, "the selector icash.menu is 632 bytes");

clockwake_need icash_parse_menu_need(const icash_parse_menu_menu *menu, int64_t time_us);
clockwake_need icash_parse_menu_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe icash_parse_menu_clock_probe;
extern const ev_module icash_parse_menu_module;

#endif
