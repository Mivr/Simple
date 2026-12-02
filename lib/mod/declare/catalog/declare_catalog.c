#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_field declare_row_fields[] = {
    {.name = "address.system", .scalar = EV_U16, .offset = offsetof(declare_row, address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "address.slot", .scalar = EV_U16, .offset = offsetof(declare_row, address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "row_kind", .scalar = EV_U8, .offset = offsetof(declare_row, row_kind), .count = 1,
     .bounded = true, .low = DECLARE_TOOL, .high = DECLARE_ENDPOINT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(declare_row, reserved), .count = 1},
    {.name = "row", .scalar = EV_U16, .offset = offsetof(declare_row, row), .count = 1,
     .bounded = true, .low = 0, .high = DECLARE_ROW_MAX},
    {.name = "wire_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(declare_row, wire_bytes), .count = 1,
     .bounded = true, .low = 0, .high = DECLARE_WIRE_MAX},
    {.name = "reserved_wire", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(declare_row, reserved_wire), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(declare_row, hash), .count = DECLARE_HASH_BYTES},
};

const ev_entry declare_row_entry = {
    .name = "declare.row", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(declare_row),
    .fields = declare_row_fields, .field_count = sizeof declare_row_fields / sizeof declare_row_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = DECLARE_WIRE_MAX};

static const ev_entry *const declare_entries[] = {
    &declare_row_entry,
};

const ev_catalog declare_library = {
    .name = "declare",
    .scope = EV_SCOPE_LIBRARY,
    .entries = declare_entries,
    .entry_count = sizeof declare_entries / sizeof declare_entries[0],
};
