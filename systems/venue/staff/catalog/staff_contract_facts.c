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

static const ev_field staff_contract_fields[] = {
    {.name = "contract", .scalar = EV_U16, .offset = offsetof(staff_contract, contract), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_CONTRACTS_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(staff_contract, kind), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_KIND_LAST},
    {.name = "reference_months", .scalar = EV_U8, .offset = offsetof(staff_contract, reference_months), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_REFERENCE_MONTHS_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_contract, person), .count = 1},
    {.name = "start_day", .scalar = EV_I32, .offset = offsetof(staff_contract, start_day), .count = 1},
    {.name = "end_day", .scalar = EV_I32, .offset = offsetof(staff_contract, end_day), .count = 1},
    {.name = "daily_minutes", .scalar = EV_U16, .offset = offsetof(staff_contract, daily_minutes), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_DAILY_MINUTES_MAX},
    {.name = "break_minutes", .scalar = EV_U8, .offset = offsetof(staff_contract, break_minutes), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_BREAK_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(staff_contract, flags), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "register_day", .scalar = EV_I32, .offset = offsetof(staff_contract, register_day), .count = 1},
    {.name = "medical_day", .scalar = EV_I32, .offset = offsetof(staff_contract, medical_day), .count = 1},
    {.name = "period_start_day", .scalar = EV_I32, .offset = offsetof(staff_contract, period_start_day), .count = 1},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_contract, position), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_POSITIONS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_contract, reserved), .count = 7},
};

static const ev_field staff_role_fields[] = {
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_role, position), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_POSITIONS_MAX},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(staff_role, role), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_ROLE_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_role, reserved), .count = 6},
};

static const ev_field staff_approval_fields[] = {
    {.name = "hash", .scalar = EV_U64, .offset = offsetof(staff_approval, hash), .count = 1},
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(staff_approval, month_day), .count = 1,
     .bounded = true, .low = STAFF_DAY_MIN, .high = STAFF_DAY_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_approval, person), .count = 1},
    {.name = "shifts", .scalar = EV_U32, .offset = offsetof(staff_approval, shifts), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_SCHEDULE_ROWS_MAX},
    {.name = "minutes", .scalar = EV_U32, .offset = offsetof(staff_approval, minutes), .count = 1},
    {.name = "late", .scalar = EV_U8, .offset = offsetof(staff_approval, late), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_approval, reserved), .count = 7},
};

static const ev_field staff_planned_fields[] = {
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(staff_planned, month_day), .count = 1,
     .bounded = true, .low = STAFF_DAY_MIN, .high = STAFF_DAY_MAX},
    {.name = "index", .scalar = EV_U16, .offset = offsetof(staff_planned, index), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_SCHEDULE_ROWS_LAST},
    {.name = "row_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(staff_planned, row_count), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_PLANNED_ROWS_MAX},
};

static const ev_field staff_contract_refusal_fields[] = {
    {.name = "subject", .scalar = EV_U32, .offset = offsetof(staff_contract_refusal, subject), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(staff_contract_refusal, command), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_CONTRACT_COMMAND_LAST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(staff_contract_refusal, reason), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_CONTRACT_REASON_LAST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_contract_refusal, reserved), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_contract_refusal, person), .count = 1},
    {.name = "reserved_tail", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(staff_contract_refusal, reserved_tail), .count = 1},
};

static const ev_field staff_raise_refusal_fields[] = {
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(staff_raise_refusal, kind), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_raise_refusal, reserved), .count = 6},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(staff_raise_refusal, subject), .count = STAFF_ID_BYTES},
};

const ev_entry staff_contracts_contract_set_entry = {
    .name = "staff.contracts_contract_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_contract),
    .fields = staff_contract_fields, .field_count = sizeof staff_contract_fields / sizeof staff_contract_fields[0]};

const ev_entry staff_contracts_role_set_entry = {
    .name = "staff.contracts_role_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_role),
    .fields = staff_role_fields, .field_count = sizeof staff_role_fields / sizeof staff_role_fields[0]};

const ev_entry staff_contracts_approved_entry = {
    .name = "staff.contracts_approved", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_approval),
    .fields = staff_approval_fields, .field_count = sizeof staff_approval_fields / sizeof staff_approval_fields[0]};

const ev_entry staff_contracts_planned_set_entry = {
    .name = "staff.contracts_planned_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_planned),
    .fields = staff_planned_fields, .field_count = sizeof staff_planned_fields / sizeof staff_planned_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = STAFF_PLANNED_TAIL_MAX, .tail_record_bytes = sizeof(staff_schedule_row),
    .tail_fields = staff_schedule_row_fields, .tail_field_count = sizeof staff_schedule_row_fields / sizeof staff_schedule_row_fields[0]};

const ev_entry staff_contracts_rejected_entry = {
    .name = "staff.contracts_rejected", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_contract_refusal),
    .fields = staff_contract_refusal_fields, .field_count = sizeof staff_contract_refusal_fields / sizeof staff_contract_refusal_fields[0]};

const ev_entry staff_raise_refused_entry = {
    .name = "staff.raise_refused", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_raise_refusal),
    .fields = staff_raise_refusal_fields, .field_count = sizeof staff_raise_refusal_fields / sizeof staff_raise_refusal_fields[0]};
