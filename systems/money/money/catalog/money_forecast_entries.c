#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_forecast_put_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(money_forecast_put, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(money_forecast_put, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(money_forecast_put, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(money_forecast_put, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_forecast_put, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(money_forecast_put, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(money_forecast_put, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(money_forecast_put, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(money_forecast_put, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_forecast_put, night), .count = 1},
    {.name = "has", .scalar = EV_U8, .offset = offsetof(money_forecast_put, has), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_forecast_put, reserved), .count = 3},
    {.name = "low_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_put, low_cents), .count = 1},
    {.name = "expected_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_put, expected_cents), .count = 1},
    {.name = "high_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_put, high_cents), .count = 1},
    {.name = "bar_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_put, bar_cents), .count = 1},
    {.name = "door_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_put, door_cents), .count = 1},
};

static const ev_field money_forecast_set_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_forecast_set, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "has", .scalar = EV_U8, .offset = offsetof(money_forecast_set, has), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_FORECAST_HAS_ALL},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(money_forecast_set, source), .count = 1,
     .bounded = true, .low = MONEY_FORECAST_IMPORT, .high = MONEY_FORECAST_HAND},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_forecast_set, reserved), .count = 2},
    {.name = "low_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_set, low_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_FORECAST_MAX_CENTS},
    {.name = "expected_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_set, expected_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_FORECAST_MAX_CENTS},
    {.name = "high_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_set, high_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_FORECAST_MAX_CENTS},
    {.name = "bar_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_set, bar_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_FORECAST_MAX_CENTS},
    {.name = "door_cents", .scalar = EV_I64, .offset = offsetof(money_forecast_set, door_cents), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_FORECAST_MAX_CENTS},
};

static const ev_field money_forecast_cleared_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_forecast_cleared, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(money_forecast_cleared, reserved), .count = 1},
};

static const ev_field money_forecast_rejected_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_forecast_rejected, night), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(money_forecast_rejected, command), .count = 1,
     .bounded = true, .low = MONEY_FORECAST_COMMAND_PUT, .high = MONEY_FORECAST_COMMAND_DROP},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(money_forecast_rejected, reason), .count = 1,
     .bounded = true, .low = MONEY_FORECAST_REJECT_BAD_FIELD, .high = MONEY_FORECAST_REJECT_FULL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_forecast_rejected, reserved), .count = 1},
};

const ev_entry money_forecast_put_entry = {
    .name = "money.forecast_put", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_forecast_put),
    .fields = money_forecast_put_fields,
    .field_count = sizeof money_forecast_put_fields / sizeof money_forecast_put_fields[0]};

const ev_entry money_forecast_set_entry = {
    .name = "money.forecast_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_forecast_set),
    .fields = money_forecast_set_fields,
    .field_count = sizeof money_forecast_set_fields / sizeof money_forecast_set_fields[0]};

const ev_entry money_forecast_cleared_entry = {
    .name = "money.forecast_cleared", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_forecast_cleared), .fields = money_forecast_cleared_fields,
    .field_count = sizeof money_forecast_cleared_fields / sizeof money_forecast_cleared_fields[0]};

const ev_entry money_forecast_rejected_entry = {
    .name = "money.forecast_rejected", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_forecast_rejected), .fields = money_forecast_rejected_fields,
    .field_count = sizeof money_forecast_rejected_fields / sizeof money_forecast_rejected_fields[0]};
