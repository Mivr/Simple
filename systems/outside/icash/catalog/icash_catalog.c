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

static const ev_field icash_listed_fields[] = {
    {.name = "listing", .scalar = EV_U8, .offset = offsetof(icash_listed, listing), .count = 1,
     .bounded = true, .low = ICASH_LISTING_COMPLETED, .high = ICASH_LISTING_OPEN},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(icash_listed, count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_LISTED_IDS},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(icash_listed, flags), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_LISTED_FLAGS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(icash_listed, reserved), .count = 1},
    {.name = "prev_id", .scalar = EV_U32, .offset = offsetof(icash_listed, prev_id), .count = 1},
    {.name = "ids", .scalar = EV_U32, .offset = offsetof(icash_listed, ids), .count = ICASH_LISTED_IDS},
};

static const ev_field icash_queued_fields[] = {
    {.name = "listing", .scalar = EV_U8, .offset = offsetof(icash_queued, listing), .count = 1,
     .bounded = true, .low = ICASH_LISTING_COMPLETED, .high = ICASH_LISTING_OPEN},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(icash_queued, count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_LISTED_IDS},
    {.name = "overflow", .scalar = EV_U8, .offset = offsetof(icash_queued, overflow), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(icash_queued, reserved), .count = 1},
    {.name = "reserved_tail", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(icash_queued, reserved_tail),
     .count = 1},
    {.name = "ids", .scalar = EV_U32, .offset = offsetof(icash_queued, ids), .count = ICASH_LISTED_IDS},
};

static const ev_field icash_refusal_text_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(icash_refusal_text, call), .count = 1},
    {.name = "reason", .scalar = EV_CHAR, .offset = offsetof(icash_refusal_text, reason), .count = ICASH_REASON_BYTES},
};

static const ev_field icash_parse_slice_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(icash_parse_slice, go_seq), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(icash_parse_slice, hash), .count = ICASH_HASH_BYTES},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(icash_parse_slice, offset), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_WALK_BYTES_MAX},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(icash_parse_slice, rows), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_WALK_BYTES_MAX},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(icash_parse_slice, phase), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_WALK_PHASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(icash_parse_slice, reserved),
     .count = ICASH_PARSE_SLICE_RESERVED_BYTES},
};

static const ev_field icash_tills_set_fields[] = {
    {.name = "door", .scalar = EV_U32, .offset = offsetof(icash_tills_set, door), .count = ICASH_TILLS_IDS},
    {.name = "bar", .scalar = EV_U32, .offset = offsetof(icash_tills_set, bar), .count = ICASH_TILLS_IDS},
    {.name = "cash", .scalar = EV_U32, .offset = offsetof(icash_tills_set, cash), .count = ICASH_TILLS_IDS},
    {.name = "card", .scalar = EV_U32, .offset = offsetof(icash_tills_set, card), .count = ICASH_TILLS_IDS},
    {.name = "tip", .scalar = EV_CHAR, .offset = offsetof(icash_tills_set, tip), .count = ICASH_TILLS_TIPS * ICASH_TILLS_TIP_BYTES},
    {.name = "tip_bytes", .scalar = EV_U8, .offset = offsetof(icash_tills_set, tip_bytes), .count = ICASH_TILLS_TIPS,
     .bounded = true, .low = 0, .high = ICASH_TILLS_TIP_BYTES},
    {.name = "door_count", .scalar = EV_U8, .offset = offsetof(icash_tills_set, door_count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_TILLS_IDS},
    {.name = "bar_count", .scalar = EV_U8, .offset = offsetof(icash_tills_set, bar_count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_TILLS_IDS},
    {.name = "cash_count", .scalar = EV_U8, .offset = offsetof(icash_tills_set, cash_count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_TILLS_IDS},
    {.name = "card_count", .scalar = EV_U8, .offset = offsetof(icash_tills_set, card_count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_TILLS_IDS},
    {.name = "tip_count", .scalar = EV_U8, .offset = offsetof(icash_tills_set, tip_count), .count = 1,
     .bounded = true, .low = 0, .high = ICASH_TILLS_TIPS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(icash_tills_set, reserved),
     .count = ICASH_TILLS_RESERVED_BYTES},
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

const ev_entry icash_listed_entry = {
    .name = "icash.listed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_listed),
    .fields = icash_listed_fields, .field_count = sizeof icash_listed_fields / sizeof icash_listed_fields[0]};

const ev_entry icash_queued_entry = {
    .name = "icash.queued", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_queued),
    .fields = icash_queued_fields, .field_count = sizeof icash_queued_fields / sizeof icash_queued_fields[0]};

const ev_entry icash_refusal_text_entry = {
    .name = "icash.refusal_text", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_refusal_text),
    .fields = icash_refusal_text_fields,
    .field_count = sizeof icash_refusal_text_fields / sizeof icash_refusal_text_fields[0]};

const ev_entry icash_parse_slice_entry = {
    .name = "icash.parse_slice", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_parse_slice),
    .fields = icash_parse_slice_fields,
    .field_count = sizeof icash_parse_slice_fields / sizeof icash_parse_slice_fields[0]};

const ev_entry icash_tills_set_entry = {
    .name = "icash.tills_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(icash_tills_set),
    .fields = icash_tills_set_fields, .field_count = sizeof icash_tills_set_fields / sizeof icash_tills_set_fields[0]};

static const ev_entry *const icash_entries[] = {
    &icash_started_entry, &icash_ended_entry, &icash_parse_next_entry, &icash_pull_again_entry,
    &icash_unsure_entry, &clock_tick_entry, &io_blob_stored_entry, &outcall_want_entry,
    &outcall_go_entry, &outcall_result_entry, &outcall_done_entry, &outcall_request_entry,
    &outcall_answered_entry, &icash_listed_entry, &icash_queued_entry, &icash_refusal_text_entry,
    &icash_parse_slice_entry, &clock_wake_entry, &icash_tills_set_entry};

static const ev_catalog *const icash_libraries[] = {&clock_library, &io_library, &outcall_library};

const ev_catalog icash_catalog = {
    .name = "outside.icash",
    .scope = ICASH_SCOPE,
    .entries = icash_entries,
    .entry_count = sizeof icash_entries / sizeof icash_entries[0],
    .libraries = icash_libraries,
    .library_count = sizeof icash_libraries / sizeof icash_libraries[0],
};
