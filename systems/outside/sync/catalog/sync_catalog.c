#include "systems/outside/sync/catalog/sync_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

static const ev_field sync_run_wanted_fields[] = {
    {.name = "adapter", .scalar = EV_U8, .offset = offsetof(sync_run_wanted, adapter), .count = 1,
     .bounded = true, .low = SYNC_ADAPTER_ICASH, .high = SYNC_ADAPTER_VIVA},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sync_run_wanted, reserved), .count = SYNC_RUN_WANTED_RESERVED_BYTES},
};

static const ev_field sync_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(sync_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(sync_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(sync_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(sync_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sync_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(sync_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(sync_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(sync_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(sync_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(sync_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SYNC_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(sync_answered, outcome), .count = 1,
     .bounded = true, .low = SYNC_OUTCOME_STATUS, .high = SYNC_OUTCOME_BAD_ARGUMENTS},
    {.name = "systems", .scalar = EV_U8, .offset = offsetof(sync_answered, systems), .count = 1,
     .bounded = true, .low = 0, .high = SYNC_SYSTEMS_ALL},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(sync_answered, reserved), .count = 1},
};

const ev_entry sync_run_wanted_entry = {
    .name = "sync.run_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sync_run_wanted),
    .fields = sync_run_wanted_fields, .field_count = sizeof sync_run_wanted_fields / sizeof sync_run_wanted_fields[0]};

const ev_entry sync_answered_entry = {
    .name = "sync.answered", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sync_answered),
    .fields = sync_answered_fields, .field_count = sizeof sync_answered_fields / sizeof sync_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = SYNC_ANSWERED_TEXT_MAX};

static const ev_entry *const sync_entries[] = {
    &sync_run_wanted_entry, &sync_answered_entry, &clock_tick_entry, &call_asked_entry,
    &call_reply_entry, &declare_row_entry, &signin_fetch_now_entry, &signin_fetch_status_entry, &clock_wake_entry};

static const ev_catalog *const sync_libraries[] = {&clock_library, &call_library, &declare_library, &signin_library};

const ev_catalog sync_catalog = {
    .name = "outside.sync",
    .scope = SYNC_SCOPE,
    .entries = sync_entries,
    .entry_count = sizeof sync_entries / sizeof sync_entries[0],
    .libraries = sync_libraries,
    .library_count = sizeof sync_libraries / sizeof sync_libraries[0],
};
