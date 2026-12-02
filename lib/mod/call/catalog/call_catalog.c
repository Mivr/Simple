#include "lib/mod/call/catalog/call_catalog.h"

static const ev_field call_request_fields[] = {
    {.name = "ticket.conn", .scalar = EV_U64, .offset = offsetof(call_request, ticket.conn), .count = 1},
    {.name = "ticket.person", .scalar = EV_U32, .offset = offsetof(call_request, ticket.person), .count = 1},
    {.name = "ticket.tool", .scalar = EV_U16, .offset = offsetof(call_request, ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "ticket.caller", .scalar = EV_U8, .offset = offsetof(call_request, ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(call_request, ticket.reserved), .count = 1},
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(call_request, starts), .count = 1},
    {.name = "address.system", .scalar = EV_U16, .offset = offsetof(call_request, address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "address.slot", .scalar = EV_U16, .offset = offsetof(call_request, address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "args_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(call_request, args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
};

static const ev_field call_reply_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(call_reply, conn), .count = 1},
    {.name = "is_error", .scalar = EV_U8, .offset = offsetof(call_reply, is_error), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "overflow", .scalar = EV_U8, .offset = offsetof(call_reply, overflow), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "rows", .scalar = EV_U16, .offset = offsetof(call_reply, rows), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(call_reply, bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_REPLY_MAX},
};

const ev_entry call_request_1_entry = {
    .name = "call.request_1", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_2_entry = {
    .name = "call.request_2", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_3_entry = {
    .name = "call.request_3", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_4_entry = {
    .name = "call.request_4", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_5_entry = {
    .name = "call.request_5", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_6_entry = {
    .name = "call.request_6", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_7_entry = {
    .name = "call.request_7", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_8_entry = {
    .name = "call.request_8", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_9_entry = {
    .name = "call.request_9", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_10_entry = {
    .name = "call.request_10", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_11_entry = {
    .name = "call.request_11", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_12_entry = {
    .name = "call.request_12", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_13_entry = {
    .name = "call.request_13", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_14_entry = {
    .name = "call.request_14", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_15_entry = {
    .name = "call.request_15", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_request_16_entry = {
    .name = "call.request_16", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_asked_entry = {
    .name = "call.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_request),
    .fields = call_request_fields, .field_count = sizeof call_request_fields / sizeof call_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_ARGS_MAX};

const ev_entry call_reply_entry = {
    .name = "call.reply", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(call_reply),
    .fields = call_reply_fields, .field_count = sizeof call_reply_fields / sizeof call_reply_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALL_REPLY_MAX};

static const ev_entry *const call_entries[] = {
    &call_request_1_entry,
    &call_request_2_entry,
    &call_request_3_entry,
    &call_request_4_entry,
    &call_request_5_entry,
    &call_request_6_entry,
    &call_request_7_entry,
    &call_request_8_entry,
    &call_request_9_entry,
    &call_request_10_entry,
    &call_request_11_entry,
    &call_request_12_entry,
    &call_request_13_entry,
    &call_request_14_entry,
    &call_request_15_entry,
    &call_request_16_entry,
    &call_asked_entry,
    &call_reply_entry,
};

const ev_catalog call_library = {
    .name = "call",
    .scope = EV_SCOPE_LIBRARY,
    .entries = call_entries,
    .entry_count = sizeof call_entries / sizeof call_entries[0],
};
