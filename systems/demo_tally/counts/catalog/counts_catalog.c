#include "systems/demo_tally/counts/catalog/counts_catalog.h"

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/roll/catalog/roll_catalog.h"

static const ev_field counts_add_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTER_MAX},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1,
     .bounded = true, .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_add, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = COUNTS_LABEL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 6},
};

static const ev_field counts_added_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_added, ticket), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1,
     .bounded = true, .low = -COUNTS_TOTAL_LIMIT, .high = COUNTS_TOTAL_LIMIT},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTERS},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_added, reserved),
     .count = 1},
};

static const ev_field counts_refused_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_refused, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(counts_refused, reason), .count = 1,
     .bounded = true, .low = COUNTS_REFUSED_FULL, .high = COUNTS_REFUSED_UNKNOWN},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
     .count = 1},
};

static const ev_field counts_ask_add_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(counts_ask_add, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(counts_ask_add, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(counts_ask_add, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(counts_ask_add, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_ask_add, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(counts_ask_add, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(counts_ask_add, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(counts_ask_add, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(counts_ask_add, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_ask_add, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTERS},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_ask_add, amount), .count = 1,
     .bounded = true, .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT},
};

static const ev_field counts_ask_show_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(counts_ask_show, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(counts_ask_show, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(counts_ask_show, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(counts_ask_show, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_ask_show, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(counts_ask_show, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(counts_ask_show, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(counts_ask_show, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(counts_ask_show, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_ask_show, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTERS},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_ask_show, reserved), .count = 1},
};

static const ev_field counts_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(counts_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(counts_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(counts_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(counts_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(counts_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(counts_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(counts_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(counts_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_answered, total), .count = 1,
     .bounded = true, .low = -COUNTS_TOTAL_LIMIT, .high = COUNTS_TOTAL_LIMIT},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_answered, counter), .count = 1,
     .bounded = true, .low = 0, .high = COUNTS_COUNTERS},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_answered, amount), .count = 1,
     .bounded = true, .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = COUNTS_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(counts_answered, outcome), .count = 1,
     .bounded = true, .low = COUNTS_OUTCOME_ADDED, .high = COUNTS_OUTCOME_BROKEN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_answered, reserved), .count = COUNTS_ANSWERED_RESERVED_BYTES},
};

const ev_entry counts_add_entry = {
    .name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_add),
    .fields = counts_add_fields, .field_count = sizeof counts_add_fields / sizeof counts_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = COUNTS_LABEL_MAX};

const ev_entry counts_added_entry = {
    .name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_added),
    .fields = counts_added_fields, .field_count = sizeof counts_added_fields / sizeof counts_added_fields[0]};

const ev_entry counts_refused_entry = {
    .name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_refused),
    .fields = counts_refused_fields, .field_count = sizeof counts_refused_fields / sizeof counts_refused_fields[0]};

const ev_entry counts_ask_add_entry = {
    .name = "counts.ask_add", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_ask_add),
    .fields = counts_ask_add_fields, .field_count = sizeof counts_ask_add_fields / sizeof counts_ask_add_fields[0]};

const ev_entry counts_ask_show_entry = {
    .name = "counts.ask_show", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_ask_show),
    .fields = counts_ask_show_fields, .field_count = sizeof counts_ask_show_fields / sizeof counts_ask_show_fields[0]};

const ev_entry counts_answered_entry = {
    .name = "counts.answered", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_answered),
    .fields = counts_answered_fields, .field_count = sizeof counts_answered_fields / sizeof counts_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = COUNTS_ANSWERED_TEXT_MAX};

static const ev_entry *const counts_entries[] = {
    &counts_add_entry, &counts_added_entry, &counts_refused_entry, &roll_present_entry,
    &counts_ask_add_entry, &counts_ask_show_entry, &counts_answered_entry, &clock_tick_entry,
    &call_asked_entry, &call_reply_entry, &declare_row_entry, &caller_ask_entry,
    &caller_known_entry, &caller_refused_entry, &clock_wake_entry};

static const ev_catalog *const counts_libraries[] = {&roll_library, &clock_library, &call_library, &declare_library,
                                                   &caller_library};

const ev_catalog counts_catalog = {
    .name = "tally.counts",
    .scope = COUNTS_SCOPE,
    .entries = counts_entries,
    .entry_count = sizeof counts_entries / sizeof counts_entries[0],
    .libraries = counts_libraries,
    .library_count = sizeof counts_libraries / sizeof counts_libraries[0],
};
