#include "lib/mod/clock/catalog/clock_catalog.h"

static const ev_field clock_tick_fields[] = {
    {.name = "missed", .scalar = EV_U32, .offset = offsetof(clock_tick, missed), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(clock_tick, reserved), .count = 1},
};

const ev_entry clock_tick_entry = {
    .name = "clock.tick", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(clock_tick),
    .fields = clock_tick_fields, .field_count = sizeof clock_tick_fields / sizeof clock_tick_fields[0]};

static const ev_entry *const clock_entries[] = {&clock_tick_entry};

const ev_catalog clock_library = {
    .name = "clock",
    .scope = EV_SCOPE_LIBRARY,
    .entries = clock_entries,
    .entry_count = sizeof clock_entries / sizeof clock_entries[0],
};
