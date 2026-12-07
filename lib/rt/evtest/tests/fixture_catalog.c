#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/tests/fixture.h"

static const ev_field add_fields[] = {
    {.name = "ticket", .scalar = EV_U32, .offset = offsetof(counts_add, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1, .bounded = true,
     .low = 1, .high = FIXTURE_COUNTERS},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1, .bounded = true,
     .low = -FIXTURE_LIMIT, .high = FIXTURE_LIMIT},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 1},
};

static const ev_field added_fields[] = {
    {.name = "ticket", .scalar = EV_U32, .offset = offsetof(counts_added, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1, .bounded = true,
     .low = 1, .high = FIXTURE_COUNTERS},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1, .bounded = true,
     .low = -FIXTURE_LIMIT, .high = FIXTURE_LIMIT},
};

static const ev_field refused_fields[] = {
    {.name = "ticket", .scalar = EV_U32, .offset = offsetof(counts_refused, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
    {.name = "reason", .scalar = EV_U32, .offset = offsetof(counts_refused, reason), .count = 1, .bounded = true,
     .low = REFUSED_UNKNOWN, .high = REFUSED_FULL},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
     .count = 1},
};

static const ev_field note_fields[] = {
    {.name = "serial", .scalar = EV_U32, .offset = offsetof(counts_note, serial), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_note, text_bytes),
     .count = 1},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_note, reserved), .count = 1},
};

static const ev_field poke_fields[] = {
    {.name = "act", .scalar = EV_U16, .offset = offsetof(counts_poke, act), .count = 1, .bounded = true, .low = 0,
     .high = POKE_HIGH},
    {.name = "arg", .scalar = EV_U16, .offset = offsetof(counts_poke, arg), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_poke, reserved), .count = 1},
};

static const ev_field signal_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(fixture_signal, value), .count = 1},
};

const ev_entry evtest_counts_add_entry = {.name = "counts.add", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(counts_add), .fields = add_fields, .field_count = 4};

const ev_entry evtest_counts_added_entry = {.name = "counts.added", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(counts_added), .fields = added_fields, .field_count = 3};

const ev_entry evtest_counts_refused_entry = {.name = "counts.refused", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(counts_refused), .fields = refused_fields,
                                       .field_count = 4};

const ev_entry counts_note_entry = {.name = "counts.note", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(counts_note), .fields = note_fields, .field_count = 3,
                                    .tail = EV_TAIL_TEXT, .tail_max_bytes = FIXTURE_NOTE_MAX};

const ev_entry counts_poke_entry = {.name = "counts.poke", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(counts_poke), .fields = poke_fields, .field_count = 3};

const ev_entry fixture_signal_entry = {.name = "other.signal", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                       .fixed_bytes = sizeof(fixture_signal), .fields = signal_fields,
                                       .field_count = 1};

static const ev_entry *const counts_entries[] = {&evtest_counts_add_entry, &evtest_counts_added_entry, &evtest_counts_refused_entry,
                                                 &counts_note_entry, &counts_poke_entry};

static const ev_entry *const signal_entries[] = {&fixture_signal_entry};

const ev_catalog fixture_counts_catalog = {.name = "fixture.counts", .scope = 1, .entries = counts_entries,
                                           .entry_count = 5};

const ev_catalog fixture_foreign_catalog = {.name = "fixture.foreign", .scope = EV_SCOPE_FOREIGN,
                                            .entries = signal_entries, .entry_count = 1};
