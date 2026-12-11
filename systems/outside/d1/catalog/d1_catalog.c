#include "systems/outside/d1/catalog/d1_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_field d1_started_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(d1_started, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(d1_started, operation), .count = 1,
     .bounded = true, .low = D1_OP_RESV_CHANGED, .high = D1_OP_PUSH},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(d1_started, reserved), .count = 1},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(d1_started, arg), .count = D1_ARG_BYTES},
};

static const ev_field d1_ended_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(d1_ended, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(d1_ended, operation), .count = 1,
     .bounded = true, .low = D1_OP_RESV_CHANGED, .high = D1_OP_PUSH},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_ended, reserved), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(d1_ended, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(d1_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "retry_after_s", .scalar = EV_U16, .offset = offsetof(d1_ended, retry_after_s), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_RETRY_AFTER_MAX},
    {.name = "commands", .scalar = EV_U32, .offset = offsetof(d1_ended, commands), .count = 1},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(d1_ended, done), .count = D1_DONE_BYTES},
};

static const ev_field d1_parse_next_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(d1_parse_next, go_seq), .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(d1_parse_next, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(d1_parse_next, operation), .count = 1,
     .bounded = true, .low = D1_OP_RESV_CHANGED, .high = D1_OP_SERIES},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(d1_parse_next, phase), .count = 1,
     .bounded = true, .low = 0, .high = D1_WALK_PHASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_parse_next, reserved), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(d1_parse_next, offset), .count = 1,
     .bounded = true, .low = 0, .high = D1_WALK_BYTES_MAX},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(d1_parse_next, rows), .count = 1,
     .bounded = true, .low = 0, .high = D1_WALK_BYTES_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(d1_parse_next, hash), .count = D1_HASH_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(d1_parse_next, arg), .count = D1_ARG_BYTES},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(d1_parse_next, done), .count = D1_DONE_BYTES},
};

static const ev_field d1_pull_again_fields[] = {
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(d1_pull_again, operation), .count = 1,
     .bounded = true, .low = D1_OP_RESV_CHANGED, .high = D1_OP_SERIES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_pull_again, reserved),
     .count = D1_PULL_AGAIN_RESERVED_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(d1_pull_again, arg), .count = D1_ARG_BYTES},
};

static const ev_field d1_unsure_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(d1_unsure, change), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(d1_unsure, reserved), .count = 1},
};

static const ev_field d1_parse_slice_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(d1_parse_slice, go_seq), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(d1_parse_slice, hash), .count = D1_HASH_BYTES},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(d1_parse_slice, offset), .count = 1,
     .bounded = true, .low = 0, .high = D1_WALK_BYTES_MAX},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(d1_parse_slice, rows), .count = 1,
     .bounded = true, .low = 0, .high = D1_WALK_BYTES_MAX},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(d1_parse_slice, phase), .count = 1,
     .bounded = true, .low = 0, .high = D1_WALK_PHASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_parse_slice, reserved),
     .count = D1_PARSE_SLICE_RESERVED_BYTES},
};

static const ev_field d1_brands_set_fields[] = {
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(d1_brands_set, count), .count = 1,
     .bounded = true, .low = 0, .high = D1_BRANDS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_brands_set, reserved),
     .count = D1_BRANDS_SET_RESERVED_BYTES},
};

static const ev_field d1_brand_row_fields[] = {
    {.name = "outside", .scalar = EV_U8, .offset = offsetof(d1_brand_row, outside), .count = D1_ID_BYTES},
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(d1_brand_row, brand), .count = 1,
     .bounded = true, .low = 1, .high = D1_BRANDS_MAX},
    {.name = "name_bytes", .scalar = EV_U8, .offset = offsetof(d1_brand_row, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = D1_BRAND_NAME_MAX},
    {.name = "url_bytes", .scalar = EV_U8, .offset = offsetof(d1_brand_row, url_bytes), .count = 1,
     .bounded = true, .low = 1, .high = D1_BRAND_URL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_brand_row, reserved),
     .count = D1_BRAND_ROW_RESERVED_BYTES},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(d1_brand_row, name), .count = D1_BRAND_NAME_MAX},
    {.name = "url", .scalar = EV_CHAR, .offset = offsetof(d1_brand_row, url), .count = D1_BRAND_URL_MAX},
    {.name = "reserved_tail", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(d1_brand_row, reserved_tail),
     .count = D1_BRAND_ROW_TAIL_BYTES},
};

const ev_entry d1_started_entry = {
    .name = "d1.started", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_started),
    .fields = d1_started_fields, .field_count = sizeof d1_started_fields / sizeof d1_started_fields[0]};

const ev_entry d1_ended_entry = {
    .name = "d1.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_ended),
    .fields = d1_ended_fields, .field_count = sizeof d1_ended_fields / sizeof d1_ended_fields[0]};

const ev_entry d1_parse_next_entry = {
    .name = "d1.parse_next", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_parse_next),
    .fields = d1_parse_next_fields, .field_count = sizeof d1_parse_next_fields / sizeof d1_parse_next_fields[0]};

const ev_entry d1_pull_again_entry = {
    .name = "d1.pull_again", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_pull_again),
    .fields = d1_pull_again_fields, .field_count = sizeof d1_pull_again_fields / sizeof d1_pull_again_fields[0]};

const ev_entry d1_unsure_entry = {
    .name = "d1.unsure", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_unsure),
    .fields = d1_unsure_fields, .field_count = sizeof d1_unsure_fields / sizeof d1_unsure_fields[0]};

const ev_entry d1_parse_slice_entry = {
    .name = "d1.parse_slice", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_parse_slice),
    .fields = d1_parse_slice_fields, .field_count = sizeof d1_parse_slice_fields / sizeof d1_parse_slice_fields[0]};

const ev_entry d1_brands_set_entry = {
    .name = "d1.brands_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(d1_brands_set),
    .fields = d1_brands_set_fields, .field_count = sizeof d1_brands_set_fields / sizeof d1_brands_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = D1_BRANDS_TAIL_MAX, .tail_record_bytes = sizeof(d1_brand_row),
    .tail_fields = d1_brand_row_fields, .tail_field_count = sizeof d1_brand_row_fields / sizeof d1_brand_row_fields[0]};

static const ev_entry *const d1_entries[] = {
    &d1_started_entry, &d1_ended_entry, &d1_parse_next_entry, &d1_pull_again_entry,
    &d1_unsure_entry, &clock_tick_entry, &io_blob_stored_entry, &outcall_want_entry,
    &outcall_go_entry, &outcall_result_entry, &outcall_done_entry, &outcall_request_entry,
    &outcall_answered_entry, &d1_parse_slice_entry, &clock_wake_entry, &d1_brands_set_entry};

static const ev_catalog *const d1_libraries[] = {&clock_library, &io_library, &outcall_library};

const ev_catalog d1_catalog = {
    .name = "outside.d1",
    .scope = D1_SCOPE,
    .entries = d1_entries,
    .entry_count = sizeof d1_entries / sizeof d1_entries[0],
    .libraries = d1_libraries,
    .library_count = sizeof d1_libraries / sizeof d1_libraries[0],
};
