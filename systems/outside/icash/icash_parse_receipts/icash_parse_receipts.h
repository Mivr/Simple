#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_ICASH_PARSE_RECEIPTS_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_ICASH_PARSE_RECEIPTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/icash/catalog/icash_catalog.h"

enum {
    ICASH_PARSE_RECEIPTS_GOS = 4,
    ICASH_PARSE_RECEIPTS_EMITS_MAX = 64,
    ICASH_PARSE_RECEIPTS_SLICES_MAX = 13,
    ICASH_PARSE_RECEIPTS_PAGE_ROWS = 100,
    ICASH_PARSE_RECEIPTS_STRING_BYTES = 4096,
    ICASH_PARSE_RECEIPTS_JSON_DEPTH = 16,
    ICASH_PARSE_RECEIPTS_MAP_IDS = 8,
    ICASH_PARSE_RECEIPTS_TIP_ITEMS = 4,
    ICASH_PARSE_RECEIPTS_TIP_BYTES = 20,
    ICASH_PARSE_RECEIPTS_UTC_OFFSET_S = 7200,
    ICASH_PARSE_RECEIPTS_PHASE_TOTAL = 1,
    ICASH_PARSE_RECEIPTS_SCRATCH_BYTES = 7168
};

enum {
    ICASH_PARSE_RECEIPTS_DRIVER_ANSWERED = 0,
    ICASH_PARSE_RECEIPTS_DRIVER_UNREACHABLE = 1,
    ICASH_PARSE_RECEIPTS_DRIVER_TLS = 2,
    ICASH_PARSE_RECEIPTS_DRIVER_TIMEOUT = 3,
    ICASH_PARSE_RECEIPTS_DRIVER_TOO_LARGE = 4,
    ICASH_PARSE_RECEIPTS_DRIVER_BAD_ANSWER = 5,
    ICASH_PARSE_RECEIPTS_DRIVER_NO_SECRET = 6,
    ICASH_PARSE_RECEIPTS_DRIVER_BUSY = 7,
    ICASH_PARSE_RECEIPTS_DRIVER_NO_ROOM = 8,
    ICASH_PARSE_RECEIPTS_DRIVER_AGAIN = 9
};

typedef struct icash_parse_receipts_go {
    uint64_t go_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t used;
    uint8_t taken;
    uint8_t arg[ICASH_ARG_BYTES];
} icash_parse_receipts_go;

typedef struct icash_parse_receipts_range {
    uint64_t low_seq;
    uint64_t high_seq;
    uint16_t operation;
    uint8_t used;
    uint8_t again;
    uint32_t reserved;
    uint8_t arg[ICASH_ARG_BYTES];
} icash_parse_receipts_range;

typedef struct icash_parse_receipts_walk {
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
} icash_parse_receipts_walk;

typedef struct icash_parse_receipts_receipts {
    icash_parse_receipts_go gos[ICASH_PARSE_RECEIPTS_GOS];
    uint32_t go_next;
    uint32_t wake_s;
    icash_parse_receipts_walk walk;
    icash_parse_receipts_range current;
    icash_parse_receipts_range last;
    uint32_t tick_at_s;
    uint32_t tick_reserved;
} icash_parse_receipts_receipts;

typedef struct icash_parse_receipts_tills {
    uint32_t door[ICASH_PARSE_RECEIPTS_MAP_IDS];
    uint32_t bar[ICASH_PARSE_RECEIPTS_MAP_IDS];
    uint32_t cash[ICASH_PARSE_RECEIPTS_MAP_IDS];
    uint32_t card[ICASH_PARSE_RECEIPTS_MAP_IDS];
    char tip[ICASH_PARSE_RECEIPTS_TIP_ITEMS][ICASH_PARSE_RECEIPTS_TIP_BYTES];
    uint8_t tip_bytes[ICASH_PARSE_RECEIPTS_TIP_ITEMS];
    uint8_t door_count;
    uint8_t bar_count;
    uint8_t cash_count;
    uint8_t card_count;
    uint8_t tip_count;
    uint8_t reserved[7];
} icash_parse_receipts_tills;

typedef struct icash_parse_receipts_state {
    icash_parse_receipts_receipts receipts;
    icash_parse_receipts_tills tills;
} icash_parse_receipts_state;

typedef struct icash_parse_receipts_scratch {
    _Alignas(16) unsigned char bytes[ICASH_PARSE_RECEIPTS_SCRATCH_BYTES];
} icash_parse_receipts_scratch;

_Static_assert(sizeof(icash_parse_receipts_go) == 72, "a go of the table is 72 bytes");
_Static_assert(sizeof(icash_parse_receipts_range) == 80, "a range of puts is 80 bytes");
_Static_assert(sizeof(icash_parse_receipts_walk) == 168, "the walk is 168 bytes");
_Static_assert(offsetof(icash_parse_receipts_receipts, walk) == 296, "the walk follows the table of gos");
_Static_assert(sizeof(icash_parse_receipts_receipts) == 632, "the selector icash.receipts is 632 bytes");
_Static_assert(offsetof(icash_parse_receipts_tills, tip_bytes) == 208, "the tip lengths follow the tip items");
_Static_assert(sizeof(icash_parse_receipts_tills) == 224, "the selector icash.tills is 224 bytes");
_Static_assert(offsetof(icash_parse_receipts_state, tills) == 632, "the tills follow the receipts");
_Static_assert(sizeof(icash_parse_receipts_tills) == sizeof(icash_tills_set), "the tills are the value of icash.tills_set");
_Static_assert(ICASH_PARSE_RECEIPTS_MAP_IDS == ICASH_TILLS_IDS, "the tills hold every id of icash.tills_set");
_Static_assert(ICASH_PARSE_RECEIPTS_TIP_ITEMS == ICASH_TILLS_TIPS, "the tills hold every tip of icash.tills_set");
_Static_assert(ICASH_PARSE_RECEIPTS_TIP_BYTES == ICASH_TILLS_TIP_BYTES, "a tip of the tills is a tip of icash.tills_set");

void icash_parse_receipts_tills_from(const icash_tills_set *event, icash_parse_receipts_tills *tills);
clockwake_need icash_parse_receipts_need(const icash_parse_receipts_receipts *receipts, int64_t time_us);
clockwake_need icash_parse_receipts_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe icash_parse_receipts_clock_probe;
extern const ev_module icash_parse_receipts_module;

#endif
