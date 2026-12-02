#include "systems/demo_tally/counts/catalog/counts_catalog.h"

#include "lib/mod/roll/catalog/roll_catalog.h"

static const ev_field counts_add_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTER_MAX},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1,
     .bounded = true, .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_add, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = COUNTS_LABEL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 6},
};

static const ev_field counts_added_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_added, ticket), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1,
     .bounded = true, .low = -COUNTS_TOTAL_LIMIT, .high = COUNTS_TOTAL_LIMIT},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTERS},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_added, reserved),
     .count = 1},
};

static const ev_field counts_refused_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_refused, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(counts_refused, reason), .count = 1,
     .bounded = true, .low = COUNTS_REFUSED_FULL, .high = COUNTS_REFUSED_UNKNOWN},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
     .count = 1},
};

const ev_entry counts_add_entry = {
    .name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_add),
    .fields = counts_add_fields, .field_count = sizeof counts_add_fields / sizeof counts_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = COUNTS_LABEL_MAX};

const ev_entry counts_added_entry = {
    .name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_added),
    .fields = counts_added_fields, .field_count = sizeof counts_added_fields / sizeof counts_added_fields[0]};

const ev_entry counts_refused_entry = {
    .name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_refused),
    .fields = counts_refused_fields, .field_count = sizeof counts_refused_fields / sizeof counts_refused_fields[0]};

static const ev_entry *const counts_entries[] = {
    &counts_add_entry, &counts_added_entry, &counts_refused_entry, &roll_present_entry};

static const ev_catalog *const counts_libraries[] = {&roll_library};

const ev_catalog counts_catalog = {
    .name = "tally.counts",
    .scope = COUNTS_SCOPE,
    .entries = counts_entries,
    .entry_count = sizeof counts_entries / sizeof counts_entries[0],
    .libraries = counts_libraries,
    .library_count = sizeof counts_libraries / sizeof counts_libraries[0],
};
