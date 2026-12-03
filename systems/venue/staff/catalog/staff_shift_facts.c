#include "systems/venue/staff/catalog/staff_catalog.h"

static const ev_field staff_default_line_fields[] = {
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_default_line, position), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_POSITIONS_MAX},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(staff_default_line, count), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_LINE_SHIFTS_MAX},
    {.name = "start_offset", .scalar = EV_I16, .offset = offsetof(staff_default_line, start_offset), .count = 1,
     .bounded = true, .low = -STAFF_OFFSET_MAX, .high = STAFF_OFFSET_MAX},
    {.name = "end_offset", .scalar = EV_I16, .offset = offsetof(staff_default_line, end_offset), .count = 1,
     .bounded = true, .low = -STAFF_OFFSET_MAX, .high = STAFF_OFFSET_MAX},
};

static const ev_field staff_position_fields[] = {
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_position, position), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_POSITIONS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_position, reserved), .count = 3},
    {.name = "pay_cents", .scalar = EV_I32, .offset = offsetof(staff_position, pay_cents), .count = 1,
     .bounded = true, .low = STAFF_PAY_NONE, .high = STAFF_PAY_MAX},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(staff_position, name), .count = STAFF_NAME_BYTES},
};

static const ev_field staff_defaults_fields[] = {
    {.name = "series", .scalar = EV_U8, .offset = offsetof(staff_defaults, series), .count = STAFF_ID_BYTES},
    {.name = "line_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(staff_defaults, line_count), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_LINES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_defaults, reserved), .count = 6},
};

static const ev_field staff_shift_row_fields[] = {
    {.name = "event", .scalar = EV_U8, .offset = offsetof(staff_shift_row, event), .count = STAFF_ID_BYTES},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_shift_row, position), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_POSITIONS_MAX},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_shift_row, slot), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_SLOT_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(staff_shift_row, flags), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_ROW_FLAGS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_shift_row, reserved), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_shift_row, person), .count = 1},
    {.name = "start_offset", .scalar = EV_I16, .offset = offsetof(staff_shift_row, start_offset), .count = 1,
     .bounded = true, .low = -STAFF_OFFSET_MAX, .high = STAFF_OFFSET_MAX},
    {.name = "end_offset", .scalar = EV_I16, .offset = offsetof(staff_shift_row, end_offset), .count = 1,
     .bounded = true, .low = -STAFF_OFFSET_MAX, .high = STAFF_OFFSET_MAX},
    {.name = "pay_cents", .scalar = EV_I32, .offset = offsetof(staff_shift_row, pay_cents), .count = 1,
     .bounded = true, .low = STAFF_PAY_NONE, .high = STAFF_PAY_MAX},
};

static const ev_field staff_row_drop_fields[] = {
    {.name = "event", .scalar = EV_U8, .offset = offsetof(staff_row_drop, event), .count = STAFF_ID_BYTES},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_row_drop, position), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_POSITIONS_MAX},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_row_drop, slot), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_SLOT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_row_drop, reserved), .count = 6},
};

static const ev_field staff_note_fields[] = {
    {.name = "event", .scalar = EV_U8, .offset = offsetof(staff_note, event), .count = STAFF_ID_BYTES},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_note, position), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_POSITIONS_MAX},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_note, slot), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_SLOT_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(staff_note, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = STAFF_NOTE_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(staff_note, reserved), .count = 1},
};

static const ev_field staff_frozen_fields[] = {
    {.name = "event", .scalar = EV_U8, .offset = offsetof(staff_frozen, event), .count = STAFF_ID_BYTES},
    {.name = "series", .scalar = EV_U8, .offset = offsetof(staff_frozen, series), .count = STAFF_ID_BYTES},
    {.name = "start_utc", .scalar = EV_I64, .offset = offsetof(staff_frozen, start_utc), .count = 1},
    {.name = "end_utc", .scalar = EV_I64, .offset = offsetof(staff_frozen, end_utc), .count = 1},
};

static const ev_field staff_shift_refusal_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(staff_shift_refusal, subject), .count = STAFF_ID_BYTES},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(staff_shift_refusal, command), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_SHIFT_COMMAND_LAST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(staff_shift_refusal, reason), .count = 1,
     .bounded = true, .low = 1, .high = STAFF_SHIFT_REASON_LAST},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(staff_shift_refusal, position), .count = 1},
    {.name = "slot", .scalar = EV_U8, .offset = offsetof(staff_shift_refusal, slot), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(staff_shift_refusal, reserved), .count = 3},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(staff_shift_refusal, person), .count = 1},
    {.name = "reserved_tail", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(staff_shift_refusal, reserved_tail), .count = 1},
};

const ev_entry staff_shifts_position_set_entry = {
    .name = "staff.shifts_position_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_position),
    .fields = staff_position_fields, .field_count = sizeof staff_position_fields / sizeof staff_position_fields[0]};

const ev_entry staff_shifts_defaults_set_entry = {
    .name = "staff.shifts_defaults_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_defaults),
    .fields = staff_defaults_fields, .field_count = sizeof staff_defaults_fields / sizeof staff_defaults_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = STAFF_DEFAULTS_TAIL_MAX, .tail_record_bytes = sizeof(staff_default_line),
    .tail_fields = staff_default_line_fields, .tail_field_count = sizeof staff_default_line_fields / sizeof staff_default_line_fields[0]};

const ev_entry staff_shifts_row_set_entry = {
    .name = "staff.shifts_row_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_shift_row),
    .fields = staff_shift_row_fields, .field_count = sizeof staff_shift_row_fields / sizeof staff_shift_row_fields[0]};

const ev_entry staff_shifts_row_dropped_entry = {
    .name = "staff.shifts_row_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_row_drop),
    .fields = staff_row_drop_fields, .field_count = sizeof staff_row_drop_fields / sizeof staff_row_drop_fields[0]};

const ev_entry staff_shifts_note_set_entry = {
    .name = "staff.shifts_note_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_note),
    .fields = staff_note_fields, .field_count = sizeof staff_note_fields / sizeof staff_note_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = STAFF_NOTE_MAX};

const ev_entry staff_shifts_event_frozen_entry = {
    .name = "staff.shifts_event_frozen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_frozen),
    .fields = staff_frozen_fields, .field_count = sizeof staff_frozen_fields / sizeof staff_frozen_fields[0]};

const ev_entry staff_shifts_rejected_entry = {
    .name = "staff.shifts_rejected", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(staff_shift_refusal),
    .fields = staff_shift_refusal_fields, .field_count = sizeof staff_shift_refusal_fields / sizeof staff_shift_refusal_fields[0]};
