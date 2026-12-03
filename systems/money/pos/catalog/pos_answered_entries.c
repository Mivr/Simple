#include "systems/money/pos/catalog/pos_catalog.h"

static const ev_field pos_answered_products_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(pos_answered_products, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(pos_answered_products, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(pos_answered_products, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(pos_answered_products, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_answered_products, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_answered_products, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(pos_answered_products, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(pos_answered_products, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_answered_products, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(pos_answered_products, key), .count = 1},
    {.name = "other", .scalar = EV_U32, .offset = offsetof(pos_answered_products, other), .count = 1},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_answered_products, group), .count = 1},
    {.name = "tax_group", .scalar = EV_U32, .offset = offsetof(pos_answered_products, tax_group), .count = 1},
    {.name = "unit", .scalar = EV_U32, .offset = offsetof(pos_answered_products, unit), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(pos_answered_products, offset), .count = 1,
     .bounded = true, .low = 0, .high = POS_LIST_OFFSET_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(pos_answered_products, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = POS_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(pos_answered_products, outcome), .count = 1,
     .bounded = true, .low = POS_OUTCOME_READ, .high = POS_OUTCOME_DROPPED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(pos_answered_products, reason), .count = 1,
     .bounded = true, .low = 0, .high = POS_REJECT_NOT_DISCARDABLE},
    {.name = "include_retired", .scalar = EV_U8, .offset = offsetof(pos_answered_products, include_retired), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(pos_answered_products, reserved), .count = 3},
};

static const ev_field pos_answered_categories_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(pos_answered_categories, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32,
     .offset = offsetof(pos_answered_categories, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(pos_answered_categories, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(pos_answered_categories, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_answered_categories, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(pos_answered_categories, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(pos_answered_categories, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(pos_answered_categories, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(pos_answered_categories, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "group", .scalar = EV_U32, .offset = offsetof(pos_answered_categories, group), .count = 1},
    {.name = "other", .scalar = EV_U32, .offset = offsetof(pos_answered_categories, other), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(pos_answered_categories, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = POS_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(pos_answered_categories, outcome), .count = 1,
     .bounded = true, .low = POS_OUTCOME_READ, .high = POS_OUTCOME_NOT_REMOVABLE},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(pos_answered_categories, reason), .count = 1,
     .bounded = true, .low = 0, .high = POS_REJECT_NOT_DISCARDABLE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(pos_answered_categories, reserved), .count = 4},
};

static const ev_field pos_imported_call_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(pos_imported_call, person), .count = 1},
    {.name = "toolset", .scalar = EV_U16, .offset = offsetof(pos_imported_call, toolset), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(pos_imported_call, tool), .count = 1},
};

const ev_entry pos_answered_products_entry = {
    .name = "pos.answered_products", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_answered_products), .fields = pos_answered_products_fields,
    .field_count = sizeof pos_answered_products_fields / sizeof pos_answered_products_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = POS_ANSWERED_TEXT_MAX};

const ev_entry pos_answered_categories_entry = {
    .name = "pos.answered_categories", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(pos_answered_categories), .fields = pos_answered_categories_fields,
    .field_count = sizeof pos_answered_categories_fields / sizeof pos_answered_categories_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = POS_ANSWERED_TEXT_MAX};

const ev_entry pos_imported_call_entry = {
    .name = "pos.imported_call", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
    .fixed_bytes = sizeof(pos_imported_call), .fields = pos_imported_call_fields,
    .field_count = sizeof pos_imported_call_fields / sizeof pos_imported_call_fields[0]};
