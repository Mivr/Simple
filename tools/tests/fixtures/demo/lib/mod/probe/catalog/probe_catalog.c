#include "lib/mod/probe/catalog/probe_catalog.h"

static const ev_field probe_nested_fields[] = {
    {.name = "call.scope", .scalar = EV_U32, .offset = offsetof(probe_nested, call.scope), .count = 1},
    {.name = "call.kind", .scalar = EV_U16, .offset = offsetof(probe_nested, call.kind), .count = 1},
    {.name = "call.reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(probe_nested, call.reserved),
     .count = 1},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(probe_nested, name), .count = PROBE_NAME_BYTES},
    {.name = "count", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = offsetof(probe_nested, count), .count = 1,
     .bounded = true, .low = 0, .high = PROBE_RECORDS_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(probe_nested, reserved),
     .count = 1},
};

static const ev_field probe_value_fields[] = {
    {.name = "value", .scalar = EV_I64, .offset = offsetof(probe_value, value), .count = 1,
     .bounded = true, .low = INT64_MIN, .high = -1},
};

const ev_entry probe_nested_entry = {
    .name = "probe.nested", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(probe_nested),
    .fields = probe_nested_fields, .field_count = sizeof probe_nested_fields / sizeof probe_nested_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = PROBE_RECORDS_MAX * sizeof(probe_value),
    .tail_record_bytes = sizeof(probe_value), .tail_fields = probe_value_fields,
    .tail_field_count = sizeof probe_value_fields / sizeof probe_value_fields[0]};

static const ev_entry *const probe_entries[] = {&probe_nested_entry};

const ev_catalog probe_library = {
    .name = "probe",
    .scope = EV_SCOPE_LIBRARY,
    .entries = probe_entries,
    .entry_count = sizeof probe_entries / sizeof probe_entries[0],
};
