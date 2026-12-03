#include "systems/venue/staff/catalog/staff_catalog.h"

static const ev_field staff_schedule_row_fields[] = {
    {.name = "start_utc", .scalar = EV_I64, .offset = offsetof(staff_schedule_row, start_utc), .count = 1},
    {.name = "end_utc", .scalar = EV_I64, .offset = offsetof(staff_schedule_row, end_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_schedule_row, person), .count = 1},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_schedule_row, position), .count = 1},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_schedule_row, slot), .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(staff_schedule_row, reserved), .count = 1},
    {.name = "event_first", .scalar = EV_U32, .offset = offsetof(staff_schedule_row, event_first), .count = 1},
    {.name = "reserved_tail", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(staff_schedule_row, reserved_tail), .count = 1},
};

static const ev_field staff_put_contract_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_put_contract, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_put_contract, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_put_contract, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_put_contract, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_contract, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_put_contract, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_put_contract, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_put_contract, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_put_contract, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "contract", .scalar = EV_U16, .offset = offsetof(staff_put_contract, contract), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(staff_put_contract, kind), .count = 1},
    {.name = "reference_months", .scalar = EV_U8, .offset = offsetof(staff_put_contract, reference_months), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_put_contract, person), .count = 1},
    {.name = "start_day", .scalar = EV_I32, .offset = offsetof(staff_put_contract, start_day), .count = 1},
    {.name = "end_day", .scalar = EV_I32, .offset = offsetof(staff_put_contract, end_day), .count = 1},
    {.name = "daily_minutes", .scalar = EV_U16, .offset = offsetof(staff_put_contract, daily_minutes), .count = 1},
    {.name = "break_minutes", .scalar = EV_U8, .offset = offsetof(staff_put_contract, break_minutes), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(staff_put_contract, flags), .count = 1},
    {.name = "register_day", .scalar = EV_I32, .offset = offsetof(staff_put_contract, register_day), .count = 1},
    {.name = "medical_day", .scalar = EV_I32, .offset = offsetof(staff_put_contract, medical_day), .count = 1},
    {.name = "period_start_day", .scalar = EV_I32, .offset = offsetof(staff_put_contract, period_start_day), .count = 1},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_put_contract, position), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_contract, reserved), .count = 7},
};

static const ev_field staff_put_role_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_put_role, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_put_role, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_put_role, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_put_role, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_role, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_put_role, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_put_role, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_put_role, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_put_role, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_put_role, position), .count = 1},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(staff_put_role, role), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_role, reserved), .count = 6},
};

static const ev_field staff_approve_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_approve, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_approve, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_approve, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_approve, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_approve, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_approve, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_approve, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_approve, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_approve, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "hash", .scalar = EV_U64, .offset = offsetof(staff_approve, hash), .count = 1},
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(staff_approve, month_day), .count = 1},
    {.name = "shifts", .scalar = EV_U32, .offset = offsetof(staff_approve, shifts), .count = 1},
    {.name = "minutes", .scalar = EV_U32, .offset = offsetof(staff_approve, minutes), .count = 1},
    {.name = "row_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(staff_approve, row_count), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_SCHEDULE_ROWS_MAX},
    {.name = "late", .scalar = EV_U8, .offset = offsetof(staff_approve, late), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_approve, reserved), .count = 1},
};

const ev_entry staff_contracts_put_entry = {
    .name = "staff.contracts_put", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_put_contract),
    .fields = staff_put_contract_fields, .field_count = sizeof staff_put_contract_fields / sizeof staff_put_contract_fields[0]};

const ev_entry staff_contracts_put_role_entry = {
    .name = "staff.contracts_put_role", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_put_role),
    .fields = staff_put_role_fields, .field_count = sizeof staff_put_role_fields / sizeof staff_put_role_fields[0]};

const ev_entry staff_contracts_approve_entry = {
    .name = "staff.contracts_approve", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_approve),
    .fields = staff_approve_fields, .field_count = sizeof staff_approve_fields / sizeof staff_approve_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = STAFF_APPROVE_TAIL_MAX, .tail_record_bytes = sizeof(staff_schedule_row),
    .tail_fields = staff_schedule_row_fields, .tail_field_count = sizeof staff_schedule_row_fields / sizeof staff_schedule_row_fields[0]};
