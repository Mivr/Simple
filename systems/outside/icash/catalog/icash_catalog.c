#include "systems/outside/icash/catalog/icash_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_field icash_started_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(icash_started, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(icash_started, operation), .count = 1,
     .bounded = true, .low = ICASH_OP_ITEMS, .high = ICASH_OP_GROUP_UPDATE},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(icash_started, reserved), .count = 1},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(icash_started, arg), .count = ICASH_ARG_BYTES},
};

static const ev_field icash_ended_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(icash_ended, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(icash_ended, operation), .count = 1,
     .bounded = true, .low = ICASH_OP_ITEMS, .high = ICASH_OP_GROUP_UPDATE},
    {.name = "note", .scalar = EV_U8, .offset = offsetof(icash_ended, note), .count = 1,
     .bounded = true, .low = ICASH_NOTE_NONE, .high = ICASH_NOTE_GIVEN_UP},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(icash_ended, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(icash_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "retry_after_s", .scalar = EV_U16, .offset = offsetof(icash_ended, retry_after_s), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_RETRY_AFTER_MAX},
    {.name = "commands", .scalar = EV_U32, .offset = offsetof(icash_ended, commands), .count = 1},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(icash_ended, done), .count = ICASH_DONE_BYTES},
};

static const ev_field icash_parse_next_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(icash_parse_next, go_seq), .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(icash_parse_next, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(icash_parse_next, operation), .count = 1,
     .bounded = true, .low = ICASH_OP_ITEMS, .high = ICASH_OP_GROUP_UPDATE},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(icash_parse_next, phase), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_WALK_PHASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(icash_parse_next, reserved), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(icash_parse_next, offset), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_WALK_BYTES_MAX},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(icash_parse_next, rows), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_WALK_BYTES_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(icash_parse_next, hash), .count = ICASH_HASH_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(icash_parse_next, arg), .count = ICASH_ARG_BYTES},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(icash_parse_next, done), .count = ICASH_DONE_BYTES},
};

static const ev_field icash_pull_again_fields[] = {
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(icash_pull_again, operation), .count = 1,
     .bounded = true, .low = ICASH_OP_ITEMS, .high = ICASH_OP_GROUP_UPDATE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(icash_pull_again, reserved),
     .count = ICASH_PULL_AGAIN_RESERVED_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(icash_pull_again, arg), .count = ICASH_ARG_BYTES},
};

static const ev_field icash_unsure_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(icash_unsure, change), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(icash_unsure, operation), .count = 1,
     .bounded = true, .low = ICASH_OP_ADD, .high = ICASH_OP_GROUP_UPDATE},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(icash_unsure, reserved), .count = 1},
};

const ev_entry icash_started_entry = {
    .name = "icash.started", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_started),
    .fields = icash_started_fields, .field_count = sizeof icash_started_fields / sizeof icash_started_fields[0]};

const ev_entry icash_ended_entry = {
    .name = "icash.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_ended),
    .fields = icash_ended_fields, .field_count = sizeof icash_ended_fields / sizeof icash_ended_fields[0]};

const ev_entry icash_parse_next_entry = {
    .name = "icash.parse_next", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_parse_next),
    .fields = icash_parse_next_fields, .field_count = sizeof icash_parse_next_fields / sizeof icash_parse_next_fields[0]};

const ev_entry icash_pull_again_entry = {
    .name = "icash.pull_again", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_pull_again),
    .fields = icash_pull_again_fields, .field_count = sizeof icash_pull_again_fields / sizeof icash_pull_again_fields[0]};

const ev_entry icash_unsure_entry = {
    .name = "icash.unsure", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_unsure),
    .fields = icash_unsure_fields, .field_count = sizeof icash_unsure_fields / sizeof icash_unsure_fields[0]};

static const ev_entry *const icash_entries[] = {
    &icash_started_entry, &icash_ended_entry, &icash_parse_next_entry, &icash_pull_again_entry,
    &icash_unsure_entry, &clock_tick_entry, &io_blob_stored_entry, &outcall_want_entry,
    &outcall_go_entry, &outcall_result_entry, &outcall_done_entry, &outcall_request_entry,
    &outcall_answered_entry};

static const ev_catalog *const icash_libraries[] = {&clock_library, &io_library, &outcall_library};

const ev_catalog icash_catalog = {
    .name = "outside.icash",
    .scope = ICASH_SCOPE,
    .entries = icash_entries,
    .entry_count = sizeof icash_entries / sizeof icash_entries[0],
    .libraries = icash_libraries,
    .library_count = sizeof icash_libraries / sizeof icash_libraries[0],
};
