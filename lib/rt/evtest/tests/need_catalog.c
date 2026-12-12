#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/tests/need.h"

static const ev_field set_fields[] = {
    {.name = "due_s", .scalar = EV_U32, .offset = offsetof(need_set, due_s), .count = 1},
    {.name = "owed", .scalar = EV_U32, .offset = offsetof(need_set, owed), .count = 1},
    {.name = "data_time", .scalar = EV_U32, .offset = offsetof(need_set, data_time), .count = 1, .bounded = true,
     .low = 0, .high = 1},
    {.name = "refuse", .scalar = EV_U32, .offset = offsetof(need_set, refuse), .count = 1, .bounded = true,
     .low = 0, .high = 1},
};

static const ev_field work_fields[] = {
    {.name = "count", .scalar = EV_U32, .offset = offsetof(need_work, count), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(need_work, reserved), .count = 1},
};

const ev_entry need_set_entry = {.name = "need.set", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                 .fixed_bytes = sizeof(need_set), .fields = set_fields, .field_count = 4};

const ev_entry need_work_entry = {.name = "need.work", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(need_work), .fields = work_fields, .field_count = 2};

const ev_entry need_seen_entry = {.name = "need.seen", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(need_work), .fields = work_fields, .field_count = 2};

static const ev_entry *const need_entries[] = {&need_set_entry, &need_work_entry, &clock_tick_entry,
                                               &clock_wake_entry, &need_seen_entry};

static const ev_catalog *const need_libraries[] = {&clock_library};

const ev_catalog need_catalog = {.name = "fixture.need", .scope = 1, .entries = need_entries, .entry_count = 5,
                                 .libraries = need_libraries, .library_count = 1};

const ev_kind_ref need_inputs[] = {
    {.kind = NEED_SET, .entry = &need_set_entry},
    {.kind = NEED_TICK, .entry = &clock_tick_entry},
    {.kind = NEED_SEEN, .entry = &need_seen_entry},
};

const uint16_t need_input_count = 3;
