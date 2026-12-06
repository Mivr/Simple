#ifndef LIB_MOD_DECLARE_DECLARE_H
#define LIB_MOD_DECLARE_DECLARE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum { DECLARE_WAIT_S = 60, DECLARE_SEND_MAX = 8 };

enum {
    DECLARE_PLACE_TOOLS = 0,
    DECLARE_PLACE_FAMILIES = 160,
    DECLARE_PLACE_ACTIONS = 184,
    DECLARE_PLACE_SERVER = 376,
    DECLARE_PLACE_ENDPOINTS = 377,
    DECLARE_PLACES = 385
};

enum { DECLARE_WAIT_BYTES = 56, DECLARE_WAIT_RESERVED_BYTES = 6, DECLARE_PROGRESS_BYTES = 21568 };

typedef struct declare_wait {
    uint8_t hash[DECLARE_HASH_BYTES];
    uint64_t seq;
    uint32_t left_s;
    uint8_t sent;
    uint8_t current;
    uint8_t fresh;
    uint8_t refused;
    uint8_t seen;
    uint8_t accepted;
    uint8_t reserved[DECLARE_WAIT_RESERVED_BYTES];
} declare_wait;

typedef struct declare_progress {
    call_address own;
    uint32_t reserved;
    declare_wait rows[DECLARE_PLACES];
} declare_progress;

typedef struct declare_state {
    declare_table table;
    declare_progress progress;
} declare_state;

typedef struct declare_scratch {
    unsigned char wire[DECLARE_WIRE_MAX];
} declare_scratch;

_Static_assert(sizeof(declare_wait) == DECLARE_WAIT_BYTES, "declare_wait is 56 bytes");
_Static_assert(offsetof(declare_wait, hash) == 0, "declare_wait.hash is at 0");
_Static_assert(offsetof(declare_wait, seq) == 32, "declare_wait.seq is at 32");
_Static_assert(offsetof(declare_wait, left_s) == 40, "declare_wait.left_s is at 40");
_Static_assert(offsetof(declare_wait, sent) == 44, "declare_wait.sent is at 44");
_Static_assert(offsetof(declare_wait, current) == 45, "declare_wait.current is at 45");
_Static_assert(offsetof(declare_wait, fresh) == 46, "declare_wait.fresh is at 46");
_Static_assert(offsetof(declare_wait, refused) == 47, "declare_wait.refused is at 47");
_Static_assert(offsetof(declare_wait, seen) == 48, "declare_wait.seen is at 48");
_Static_assert(offsetof(declare_wait, accepted) == 49, "declare_wait.accepted is at 49");
_Static_assert(offsetof(declare_wait, reserved) == 50, "declare_wait.reserved is at 50");
_Static_assert(sizeof(declare_progress) == DECLARE_PROGRESS_BYTES, "declare_progress is 21,568 bytes");
_Static_assert(offsetof(declare_progress, own) == 0, "declare_progress.own is at 0");
_Static_assert(offsetof(declare_progress, reserved) == 4, "declare_progress.reserved is at 4");
_Static_assert(offsetof(declare_progress, rows) == 8, "declare_progress.rows is at 8");
_Static_assert(sizeof(declare_table) == 48, "declare_table is 48 bytes");
_Static_assert(offsetof(declare_state, progress) == 48, "declare_state.progress is at 48");
_Static_assert(sizeof(declare_state) == 21616, "declare_state is 21,616 bytes");
_Static_assert(sizeof(declare_scratch) == DECLARE_WIRE_MAX, "the scratch is one wire");
_Static_assert(DECLARE_PLACES == ENDPOINTS_TOOLS_MAX + ENDPOINTS_FAMILIES_MAX + ENDPOINTS_ACTIONS_MAX + 1 + ENDPOINTS_ROWS_MAX,
               "one place for every row a table can hold");

extern const ev_module declare_module;

#endif
