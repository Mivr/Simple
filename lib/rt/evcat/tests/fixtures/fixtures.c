#include "lib/rt/evcat/tests/fixtures/fixtures.h"

#include <stddef.h>

static const ev_field counts_add_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1, .bounded = true,
     .low = 1, .high = 1000},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1, .bounded = true,
     .low = -1000, .high = 1000},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_add, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 32},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 6},
};

static const ev_field counts_added_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_added, ticket), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1, .bounded = true,
     .low = -5000, .high = 5000},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1, .bounded = true,
     .low = 1, .high = 64},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_added, reserved),
     .count = 1},
};

static const ev_field counts_refused_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_refused, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(counts_refused, reason), .count = 1, .bounded = true,
     .low = 1, .high = 2},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
     .count = 1},
};

static const ev_field roll_present_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(roll_present, starts), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(roll_present, system), .count = 1, .bounded = true,
     .low = 1, .high = 16},
    {.name = "base", .scalar = EV_U16, .offset = offsetof(roll_present, base), .count = 1},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(roll_present, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 32},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(roll_present, reserved),
     .count = 1},
};

static const ev_field desk_ask_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_ask, request), .count = 1, .bounded = true,
     .low = 0, .high = 255},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_ask, counter), .count = 1},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(desk_ask, amount), .count = 1},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(desk_ask, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 32},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_ask, reserved), .count = 2},
};

static const ev_field desk_waiting_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_waiting, request), .count = 1, .bounded = true,
     .low = 0, .high = 255},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(desk_waiting, reserved),
     .count = 1},
};

static const ev_field desk_answer_fields[] = {
    {.name = "total", .scalar = EV_I64, .offset = offsetof(desk_answer, total), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_answer, counter), .count = 1},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_answer, request), .count = 1, .bounded = true,
     .low = 0, .high = 255},
    {.name = "outcome", .scalar = EV_U16, .offset = offsetof(desk_answer, outcome), .count = 1, .bounded = true,
     .low = 1, .high = 5},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_answer, reserved), .count = 6},
};

static const ev_field probe_nested_fields[] = {
    {.name = "call.scope", .scalar = EV_U32, .offset = offsetof(probe_nested, call.scope), .count = 1},
    {.name = "call.kind", .scalar = EV_U16, .offset = offsetof(probe_nested, call.kind), .count = 1},
    {.name = "call.reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(probe_nested, call.reserved),
     .count = 1},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(probe_nested, name), .count = 16},
    {.name = "count", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = offsetof(probe_nested, count), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(probe_nested, reserved),
     .count = 1},
};

static const ev_field probe_record_fields[] = {
    {.name = "value", .scalar = EV_I64, .offset = offsetof(probe_record, value), .count = 1},
};

const ev_entry evcat_counts_add_entry = {
    .name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_add),
    .fields = counts_add_fields, .field_count = sizeof counts_add_fields / sizeof counts_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 32};

const ev_entry evcat_counts_added_entry = {
    .name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_added),
    .fields = counts_added_fields, .field_count = sizeof counts_added_fields / sizeof counts_added_fields[0]};

const ev_entry evcat_counts_refused_entry = {
    .name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_refused),
    .fields = counts_refused_fields, .field_count = sizeof counts_refused_fields / sizeof counts_refused_fields[0]};

const ev_entry evcat_roll_present_entry = {
    .name = "roll.present", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(roll_present),
    .fields = roll_present_fields, .field_count = sizeof roll_present_fields / sizeof roll_present_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 32};

const ev_entry evcat_desk_ask_entry = {
    .name = "desk.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_ask),
    .fields = desk_ask_fields, .field_count = sizeof desk_ask_fields / sizeof desk_ask_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = 32};

const ev_entry evcat_desk_waiting_entry = {
    .name = "desk.waiting", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_waiting),
    .fields = desk_waiting_fields, .field_count = sizeof desk_waiting_fields / sizeof desk_waiting_fields[0]};

const ev_entry evcat_desk_answer_entry = {
    .name = "desk.answer", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(desk_answer),
    .fields = desk_answer_fields, .field_count = sizeof desk_answer_fields / sizeof desk_answer_fields[0]};

const ev_entry probe_nested_entry = {
    .name = "probe.nested", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(probe_nested),
    .fields = probe_nested_fields, .field_count = sizeof probe_nested_fields / sizeof probe_nested_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = 64, .tail_record_bytes = sizeof(probe_record),
    .tail_fields = probe_record_fields, .tail_field_count = 1};

static const ev_entry *const roll_entries[] = {&evcat_roll_present_entry};

const ev_catalog evcat_roll_library = {.name = "roll", .scope = EV_SCOPE_LIBRARY, .entries = roll_entries, .entry_count = 1};

static const ev_catalog *const listed_roll[] = {&evcat_roll_library};

static const ev_entry *const counts_entries[] = {
    &evcat_counts_add_entry, &evcat_counts_added_entry, &evcat_counts_refused_entry, &evcat_roll_present_entry};

const ev_catalog evcat_counts_catalog = {.name = "tally.counts", .scope = 1, .entries = counts_entries, .entry_count = 4,
                                   .libraries = listed_roll, .library_count = 1};

static const ev_entry *const desk_entries[] = {
    &evcat_desk_ask_entry, &evcat_desk_waiting_entry, &evcat_desk_answer_entry, &evcat_roll_present_entry};

const ev_catalog evcat_desk_catalog = {.name = "kiosk.desk", .scope = 1, .entries = desk_entries, .entry_count = 4,
                                 .libraries = listed_roll, .library_count = 1};

static const ev_entry *const foreign_entries[] = {&evcat_counts_add_entry, &evcat_counts_added_entry, &evcat_counts_refused_entry};

const ev_catalog evcat_kiosk_foreign_catalog = {.name = "kiosk.foreign", .scope = EV_SCOPE_FOREIGN,
                                          .entries = foreign_entries, .entry_count = 3};
