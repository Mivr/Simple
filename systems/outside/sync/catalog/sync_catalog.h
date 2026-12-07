#ifndef SYSTEMS_OUTSIDE_SYNC_CATALOG_SYNC_CATALOG_H
#define SYSTEMS_OUTSIDE_SYNC_CATALOG_SYNC_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    SYNC_SCOPE = 4,
    SYNC_RUN_WANTED = SYNC_SCOPE * EV_SCOPE_KINDS + 0,
    SYNC_ANSWERED = SYNC_SCOPE * EV_SCOPE_KINDS + 1,
    SYNC_CLOCK_TICK = SYNC_SCOPE * EV_SCOPE_KINDS + 2,
    SYNC_CALL_ASKED = SYNC_SCOPE * EV_SCOPE_KINDS + 3,
    SYNC_CALL_REPLY = SYNC_SCOPE * EV_SCOPE_KINDS + 4,
    SYNC_DECLARE_ROW = SYNC_SCOPE * EV_SCOPE_KINDS + 5,
    SYNC_SIGNIN_FETCH_NOW = SYNC_SCOPE * EV_SCOPE_KINDS + 6,
    SYNC_SIGNIN_FETCH_STATUS = SYNC_SCOPE * EV_SCOPE_KINDS + 7,
    SYNC_CLOCK_WAKE = SYNC_SCOPE * EV_SCOPE_KINDS + 8
};

enum { SYNC_ENTRY_COUNT = 9, SYNC_OWN_COUNT = 2, SYNC_LIBRARY_COUNT = 4, SYNC_TOOLS = 2 };

enum { SYNC_TOOL_STATUS = 0, SYNC_TOOL_NOW = 1, SYNC_TOOL_COUNT = 2 };

enum {
    SYNC_RUN_WANTED_BYTES = 8,
    SYNC_ANSWERED_BYTES = 40,
    SYNC_RUN_WANTED_RESERVED_BYTES = 7,
    SYNC_ANSWERED_TEXT_MAX = 256
};

enum { SYNC_ADAPTER_ICASH = 1, SYNC_ADAPTER_D1 = 2, SYNC_ADAPTER_VIVA = 3 };

enum {
    SYNC_SYSTEM_POS = 1,
    SYNC_SYSTEM_ACCESS = 2,
    SYNC_SYSTEM_D1 = 4,
    SYNC_SYSTEM_VIVA = 8,
    SYNC_SYSTEMS_ALL = 15
};

enum { SYNC_OUTCOME_STATUS = 1, SYNC_OUTCOME_REQUESTED = 2, SYNC_OUTCOME_BAD_ARGUMENTS = 3 };

typedef struct sync_run_wanted {
    uint8_t adapter;
    uint8_t reserved[SYNC_RUN_WANTED_RESERVED_BYTES];
} sync_run_wanted;

typedef struct sync_answered {
    call_request call;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t systems;
    uint32_t reserved;
} sync_answered;

_Static_assert(sizeof(sync_run_wanted) == SYNC_RUN_WANTED_BYTES, "sync.run_wanted is 8 bytes");
_Static_assert(offsetof(sync_run_wanted, reserved) == 1, "sync_run_wanted.reserved is at 1");
_Static_assert(sizeof(sync_answered) == SYNC_ANSWERED_BYTES, "sync.answered is 40 bytes");
_Static_assert(offsetof(sync_answered, text_bytes) == 32, "sync_answered.text_bytes is at 32");
_Static_assert(offsetof(sync_answered, outcome) == 34, "sync_answered.outcome is at 34");
_Static_assert(offsetof(sync_answered, systems) == 35, "sync_answered.systems is at 35");
_Static_assert(offsetof(sync_answered, reserved) == 36, "sync_answered.reserved is at 36");

extern const ev_entry sync_run_wanted_entry;
extern const ev_entry sync_answered_entry;
extern const ev_catalog sync_catalog;
extern const declare_tool sync_rows[];
extern const declare_table sync_table;

#endif
