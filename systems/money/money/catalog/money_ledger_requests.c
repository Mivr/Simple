#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_ledger_add_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(money_ledger_add, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(money_ledger_add, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(money_ledger_add, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(money_ledger_add, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_add, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(money_ledger_add, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(money_ledger_add, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(money_ledger_add, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(money_ledger_add, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_ledger_add, night), .count = 1},
    {.name = "amount_cents", .scalar = EV_I32, .offset = offsetof(money_ledger_add, amount_cents), .count = 1},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_ledger_add, replaces), .count = 1},
    {.name = "direction", .scalar = EV_U8, .offset = offsetof(money_ledger_add, direction), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(money_ledger_add, kind), .count = 1},
    {.name = "category", .scalar = EV_U8, .offset = offsetof(money_ledger_add, category), .count = 1},
    {.name = "till", .scalar = EV_U8, .offset = offsetof(money_ledger_add, till), .count = 1},
    {.name = "counterparty_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_add, counterparty_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_COUNTERPARTY_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_add, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_NOTE_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(money_ledger_add, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_add, reserved), .count = 3},
};

static const ev_field money_ledger_void_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(money_ledger_void, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(money_ledger_void, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(money_ledger_void, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(money_ledger_void, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_void, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(money_ledger_void, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(money_ledger_void, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(money_ledger_void, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(money_ledger_void, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "entry", .scalar = EV_U32, .offset = offsetof(money_ledger_void, entry), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(money_ledger_void, flags), .count = 1},
    {.name = "reason_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_void, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_void, reserved), .count = 2},
};

static const ev_field money_ledger_count_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(money_ledger_count, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(money_ledger_count, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(money_ledger_count, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(money_ledger_count, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_count, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(money_ledger_count, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(money_ledger_count, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(money_ledger_count, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(money_ledger_count, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_ledger_count, night), .count = 1},
    {.name = "counted_cents", .scalar = EV_I32, .offset = offsetof(money_ledger_count, counted_cents), .count = 1},
    {.name = "coins_cents", .scalar = EV_I32, .offset = offsetof(money_ledger_count, coins_cents), .count = 1},
    {.name = "pieces", .scalar = EV_U16, .offset = offsetof(money_ledger_count, pieces), .count = MONEY_DENOMINATIONS},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_ledger_count, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_NOTE_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(money_ledger_count, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_ledger_count, reserved), .count = 7},
};

static const ev_field money_imported_call_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_imported_call, person), .count = 1},
    {.name = "toolset", .scalar = EV_U16, .offset = offsetof(money_imported_call, toolset), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(money_imported_call, tool), .count = 1},
};

const ev_entry money_ledger_add_entry = {
    .name = "money.ledger_add", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_ledger_add),
    .fields = money_ledger_add_fields, .field_count = sizeof money_ledger_add_fields / sizeof money_ledger_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_ENTRY_TEXT_MAX};

const ev_entry money_ledger_void_entry = {
    .name = "money.ledger_void", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_ledger_void),
    .fields = money_ledger_void_fields, .field_count = sizeof money_ledger_void_fields / sizeof money_ledger_void_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_REASON_MAX};

const ev_entry money_ledger_count_entry = {
    .name = "money.ledger_count", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_ledger_count),
    .fields = money_ledger_count_fields, .field_count = sizeof money_ledger_count_fields / sizeof money_ledger_count_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_NOTE_MAX};

const ev_entry money_imported_call_entry = {
    .name = "money.imported_call", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(money_imported_call),
    .fields = money_imported_call_fields,
    .field_count = sizeof money_imported_call_fields / sizeof money_imported_call_fields[0]};
