#include "systems/money/pos/catalog/pos_catalog.h"

static const ev_field pos_request_add_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(pos_request_add, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(pos_request_add, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(pos_request_add, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(pos_request_add, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_add, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_request_add, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(pos_request_add, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(pos_request_add, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_request_add, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "price_cents", .scalar = EV_I32, .offset = offsetof(pos_request_add, price_cents), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_request_add, group), .count = 1},
    {.name = "tax_group", .scalar = EV_U32, .offset = offsetof(pos_request_add, tax_group), .count = 1},
    {.name = "unit", .scalar = EV_U32, .offset = offsetof(pos_request_add, unit), .count = 1},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_request_add, name), .count = 56},
};

static const ev_field pos_request_change_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(pos_request_change, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(pos_request_change, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(pos_request_change, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(pos_request_change, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_change, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_request_change, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(pos_request_change, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(pos_request_change, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_request_change, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_request_change, key), .count = 1},
    {.name = "price_cents", .scalar = EV_I32, .offset = offsetof(pos_request_change, price_cents), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_request_change, group), .count = 1},
    {.name = "mask", .scalar = EV_U8, .offset = offsetof(pos_request_change, mask), .count = 1},
    {.name = "forbid", .scalar = EV_U8, .offset = offsetof(pos_request_change, forbid), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_request_change, reserved), .count = 2},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_request_change, name), .count = 56},
};

static const ev_field pos_request_category_add_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(pos_request_category_add, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32,
     .offset = offsetof(pos_request_category_add, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(pos_request_category_add, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8,
     .offset = offsetof(pos_request_category_add, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_category_add, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_request_category_add, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_add, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(pos_request_category_add, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_request_category_add, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "order", .scalar = EV_U32, .offset = offsetof(pos_request_category_add, order), .count = 1},
    {.name = "mask", .scalar = EV_U8, .offset = offsetof(pos_request_category_add, mask), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_category_add, reserved), .count = 3},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_request_category_add, name), .count = 56},
};

static const ev_field pos_request_category_change_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64,
     .offset = offsetof(pos_request_category_change, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32,
     .offset = offsetof(pos_request_category_change, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_change, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8,
     .offset = offsetof(pos_request_category_change, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_category_change, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_request_category_change, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_change, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_change, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_request_category_change, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_request_category_change, group), .count = 1},
    {.name = "order", .scalar = EV_U16, .offset = offsetof(pos_request_category_change, order), .count = 1},
    {.name = "mask", .scalar = EV_U8, .offset = offsetof(pos_request_category_change, mask), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_category_change, reserved), .count = 1},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(pos_request_category_change, name), .count = 56},
};

static const ev_field pos_request_category_discard_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64,
     .offset = offsetof(pos_request_category_discard, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32,
     .offset = offsetof(pos_request_category_discard, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_discard, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8,
     .offset = offsetof(pos_request_category_discard, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_request_category_discard, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_request_category_discard, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_discard, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16,
     .offset = offsetof(pos_request_category_discard, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_request_category_discard, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_request_category_discard, group), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED,
     .offset = offsetof(pos_request_category_discard, reserved), .count = 1},
};

const ev_entry pos_request_add_entry = {
    .name = "pos.request_add", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_request_add), .fields = pos_request_add_fields,
    .field_count = sizeof pos_request_add_fields / sizeof pos_request_add_fields[0]};

const ev_entry pos_request_change_entry = {
    .name = "pos.request_change", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_request_change), .fields = pos_request_change_fields,
    .field_count = sizeof pos_request_change_fields / sizeof pos_request_change_fields[0]};

const ev_entry pos_request_category_add_entry = {
    .name = "pos.request_category_add", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_request_category_add), .fields = pos_request_category_add_fields,
    .field_count = sizeof pos_request_category_add_fields / sizeof pos_request_category_add_fields[0]};

const ev_entry pos_request_category_change_entry = {
    .name = "pos.request_category_change", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_request_category_change), .fields = pos_request_category_change_fields,
    .field_count = sizeof pos_request_category_change_fields / sizeof pos_request_category_change_fields[0]};

const ev_entry pos_request_category_discard_entry = {
    .name = "pos.request_category_discard", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_request_category_discard), .fields = pos_request_category_discard_fields,
    .field_count = sizeof pos_request_category_discard_fields / sizeof pos_request_category_discard_fields[0]};
