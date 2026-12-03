#include "systems/venue/staff/catalog/staff_catalog.h"

static const ev_field staff_request_line_fields[] = {
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_request_line, position), .count = 1},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(staff_request_line, count), .count = 1},
    {.name = "start_offset", .scalar = EV_I16, .offset = offsetof(staff_request_line, start_offset), .count = 1},
    {.name = "end_offset", .scalar = EV_I16, .offset = offsetof(staff_request_line, end_offset), .count = 1},
};

static const ev_field staff_put_position_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_put_position, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_put_position, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_put_position, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_put_position, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_position, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_put_position, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_put_position, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_put_position, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_put_position, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_put_position, position), .count = 1},
    {.name = "reserved_position", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_position, reserved_position), .count = 3},
    {.name = "pay_cents", .scalar = EV_I32, .offset = offsetof(staff_put_position, pay_cents), .count = 1},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(staff_put_position, name), .count = STAFF_NAME_BYTES},
};

static const ev_field staff_put_defaults_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_put_defaults, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_put_defaults, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_put_defaults, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_put_defaults, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_defaults, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_put_defaults, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_put_defaults, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_put_defaults, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_put_defaults, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "series", .scalar = EV_U8, .offset = offsetof(staff_put_defaults, series), .count = STAFF_ID_BYTES},
    {.name = "line_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(staff_put_defaults, line_count), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_LINES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_defaults, reserved), .count = 6},
};

static const ev_field staff_put_shift_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_put_shift, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_put_shift, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_put_shift, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_put_shift, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_shift, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_put_shift, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_put_shift, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_put_shift, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_put_shift, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(staff_put_shift, event), .count = STAFF_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_put_shift, person), .count = 1},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_put_shift, position), .count = 1},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_put_shift, slot), .count = 1},
    {.name = "fix", .scalar = EV_U8, .offset = offsetof(staff_put_shift, fix), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_FIX_ALL},
    {.name = "note_given", .scalar = EV_U8, .offset = offsetof(staff_put_shift, note_given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "start_offset", .scalar = EV_I16, .offset = offsetof(staff_put_shift, start_offset), .count = 1},
    {.name = "end_offset", .scalar = EV_I16, .offset = offsetof(staff_put_shift, end_offset), .count = 1},
    {.name = "pay_cents", .scalar = EV_I32, .offset = offsetof(staff_put_shift, pay_cents), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(staff_put_shift, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_NOTE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_put_shift, reserved), .count = 6},
};

static const ev_field staff_shift_key_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(staff_shift_key, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(staff_shift_key, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(staff_shift_key, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(staff_shift_key, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_shift_key, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(staff_shift_key, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(staff_shift_key, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(staff_shift_key, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(staff_shift_key, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(staff_shift_key, event), .count = STAFF_ID_BYTES},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_shift_key, position), .count = 1},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_shift_key, slot), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_shift_key, reserved), .count = 6},
};

const ev_entry staff_shifts_put_position_entry = {
    .name = "staff.shifts_put_position", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_put_position),
    .fields = staff_put_position_fields, .field_count = sizeof staff_put_position_fields / sizeof staff_put_position_fields[0]};

const ev_entry staff_shifts_put_defaults_entry = {
    .name = "staff.shifts_put_defaults", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_put_defaults),
    .fields = staff_put_defaults_fields, .field_count = sizeof staff_put_defaults_fields / sizeof staff_put_defaults_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = STAFF_DEFAULTS_TAIL_MAX, .tail_record_bytes = sizeof(staff_request_line),
    .tail_fields = staff_request_line_fields, .tail_field_count = sizeof staff_request_line_fields / sizeof staff_request_line_fields[0]};

const ev_entry staff_shifts_assign_entry = {
    .name = "staff.shifts_assign", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_put_shift),
    .fields = staff_put_shift_fields, .field_count = sizeof staff_put_shift_fields / sizeof staff_put_shift_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = STAFF_NOTE_MAX};

const ev_entry staff_shifts_unassign_entry = {
    .name = "staff.shifts_unassign", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_shift_key),
    .fields = staff_shift_key_fields, .field_count = sizeof staff_shift_key_fields / sizeof staff_shift_key_fields[0]};

const ev_entry staff_shifts_add_entry = {
    .name = "staff.shifts_add", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_put_shift),
    .fields = staff_put_shift_fields, .field_count = sizeof staff_put_shift_fields / sizeof staff_put_shift_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = STAFF_NOTE_MAX};

const ev_entry staff_shifts_remove_entry = {
    .name = "staff.shifts_remove", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_shift_key),
    .fields = staff_shift_key_fields, .field_count = sizeof staff_shift_key_fields / sizeof staff_shift_key_fields[0]};
