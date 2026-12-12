#include "systems/outside/viva/catalog/viva_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_field viva_started_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(viva_started, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(viva_started, operation), .count = 1,
     .bounded = true, .low = VIVA_OP_SALES, .high = VIVA_OP_TOKEN},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(viva_started, reserved), .count = 1},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(viva_started, arg), .count = VIVA_ARG_BYTES},
};

static const ev_field viva_ended_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(viva_ended, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(viva_ended, operation), .count = 1,
     .bounded = true, .low = VIVA_OP_SALES, .high = VIVA_OP_TOKEN},
    {.name = "note", .scalar = EV_U8, .offset = offsetof(viva_ended, note), .count = 1,
     .bounded = true, .low = VIVA_NOTE_NONE, .high = VIVA_NOTE_GIVEN_UP},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(viva_ended, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(viva_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "retry_after_s", .scalar = EV_U16, .offset = offsetof(viva_ended, retry_after_s), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_RETRY_AFTER_MAX},
    {.name = "commands", .scalar = EV_U32, .offset = offsetof(viva_ended, commands), .count = 1},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(viva_ended, done), .count = VIVA_DONE_BYTES},
};

static const ev_field viva_parse_next_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(viva_parse_next, go_seq), .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(viva_parse_next, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(viva_parse_next, operation), .count = 1,
     .bounded = true, .low = VIVA_OP_SALES, .high = VIVA_OP_ACCOUNT_TXNS},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(viva_parse_next, phase), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_WALK_PHASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(viva_parse_next, reserved), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(viva_parse_next, offset), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_WALK_BYTES_MAX},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(viva_parse_next, rows), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_WALK_BYTES_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(viva_parse_next, hash), .count = VIVA_HASH_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(viva_parse_next, arg), .count = VIVA_ARG_BYTES},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(viva_parse_next, done), .count = VIVA_DONE_BYTES},
};

static const ev_field viva_pull_again_fields[] = {
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(viva_pull_again, operation), .count = 1,
     .bounded = true, .low = VIVA_OP_SALES, .high = VIVA_OP_ACCOUNT_TXNS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(viva_pull_again, reserved),
     .count = VIVA_PULL_AGAIN_RESERVED_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(viva_pull_again, arg), .count = VIVA_ARG_BYTES},
};

static const ev_field viva_unsure_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(viva_unsure, call), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(viva_unsure, operation), .count = 1,
     .bounded = true, .low = VIVA_OP_SALES, .high = VIVA_OP_TOKEN},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(viva_unsure, reserved), .count = 1},
};

static const ev_field viva_raise_refused_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(viva_raise_refused, subject), .count = VIVA_SUBJECT_BYTES},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(viva_raise_refused, kind), .count = 1,
     .bounded = true, .low = VIVA_NOTIFY_ADAPTER_FAILING, .high = VIVA_NOTIFY_ADAPTER_FAILING},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(viva_raise_refused, reserved),
     .count = VIVA_RAISE_REFUSED_RESERVED_BYTES},
};

static const ev_field viva_parse_slice_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(viva_parse_slice, go_seq), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(viva_parse_slice, hash), .count = VIVA_HASH_BYTES},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(viva_parse_slice, offset), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_WALK_BYTES_MAX},
    {.name = "rows", .scalar = EV_U32, .offset = offsetof(viva_parse_slice, rows), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_WALK_BYTES_MAX},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(viva_parse_slice, phase), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_WALK_PHASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(viva_parse_slice, reserved),
     .count = VIVA_PARSE_SLICE_RESERVED_BYTES},
};

static const ev_field viva_config_set_fields[] = {
    {.name = "terminals", .scalar = EV_U32, .offset = offsetof(viva_config_set, terminals), .count = VIVA_CONFIG_TERMINALS},
    {.name = "start_day", .scalar = EV_I32, .offset = offsetof(viva_config_set, start_day), .count = 1},
    {.name = "terminal_count", .scalar = EV_U8, .offset = offsetof(viva_config_set, terminal_count), .count = 1,
     .bounded = true, .low = 0, .high = VIVA_CONFIG_TERMINALS},
    {.name = "start_set", .scalar = EV_U8, .offset = offsetof(viva_config_set, start_set), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(viva_config_set, reserved),
     .count = VIVA_CONFIG_RESERVED_BYTES},
};

static const ev_field viva_account_set_fields[] = {
    {.name = "keys", .scalar = EV_U8, .offset = offsetof(viva_account_set, keys), .count = 1, .bounded = true, .low = 0,
     .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(viva_account_set, reserved),
     .count = VIVA_ACCOUNT_RESERVED_BYTES},
};

const ev_entry viva_started_entry = {
    .name = "viva.started", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_started),
    .fields = viva_started_fields, .field_count = sizeof viva_started_fields / sizeof viva_started_fields[0]};

const ev_entry viva_ended_entry = {
    .name = "viva.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_ended),
    .fields = viva_ended_fields, .field_count = sizeof viva_ended_fields / sizeof viva_ended_fields[0]};

const ev_entry viva_parse_next_entry = {
    .name = "viva.parse_next", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_parse_next),
    .fields = viva_parse_next_fields, .field_count = sizeof viva_parse_next_fields / sizeof viva_parse_next_fields[0]};

const ev_entry viva_pull_again_entry = {
    .name = "viva.pull_again", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_pull_again),
    .fields = viva_pull_again_fields, .field_count = sizeof viva_pull_again_fields / sizeof viva_pull_again_fields[0]};

const ev_entry viva_unsure_entry = {
    .name = "viva.unsure", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_unsure),
    .fields = viva_unsure_fields, .field_count = sizeof viva_unsure_fields / sizeof viva_unsure_fields[0]};

const ev_entry viva_raise_refused_entry = {
    .name = "viva.raise_refused", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_raise_refused),
    .fields = viva_raise_refused_fields,
    .field_count = sizeof viva_raise_refused_fields / sizeof viva_raise_refused_fields[0]};

const ev_entry viva_parse_slice_entry = {
    .name = "viva.parse_slice", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_parse_slice),
    .fields = viva_parse_slice_fields,
    .field_count = sizeof viva_parse_slice_fields / sizeof viva_parse_slice_fields[0]};

const ev_entry viva_config_set_entry = {
    .name = "viva.config_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_config_set),
    .fields = viva_config_set_fields,
    .field_count = sizeof viva_config_set_fields / sizeof viva_config_set_fields[0]};

const ev_entry viva_account_set_entry = {
    .name = "viva.account_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(viva_account_set),
    .fields = viva_account_set_fields,
    .field_count = sizeof viva_account_set_fields / sizeof viva_account_set_fields[0]};

static const ev_entry *const viva_entries[] = {
    &viva_started_entry, &viva_ended_entry, &viva_parse_next_entry, &viva_pull_again_entry,
    &viva_unsure_entry, &viva_raise_refused_entry, &clock_tick_entry, &io_blob_stored_entry, &outcall_want_entry,
    &outcall_go_entry, &outcall_result_entry, &outcall_done_entry, &outcall_request_entry,
    &outcall_answered_entry, &viva_parse_slice_entry, &clock_wake_entry, &viva_config_set_entry,
    &viva_account_set_entry};

static const ev_catalog *const viva_libraries[] = {&clock_library, &io_library, &outcall_library};

const ev_catalog viva_catalog = {
    .name = "outside.viva",
    .scope = VIVA_SCOPE,
    .entries = viva_entries,
    .entry_count = sizeof viva_entries / sizeof viva_entries[0],
    .libraries = viva_libraries,
    .library_count = sizeof viva_libraries / sizeof viva_libraries[0],
};

static bool gap_is_zero(const viva_done_token *done) {
    for (size_t index = 0; index < sizeof done->reserved_gap; index++)
        if (done->reserved_gap[index] != 0) return false;
    for (size_t index = 0; index < sizeof done->reserved; index++)
        if (done->reserved[index] != 0) return false;
    return true;
}

bool viva_done_token_valid(const viva_done_token *done) {
    if (done == NULL) return false;
    if (done->expires_in_s < VIVA_TOKEN_LIFE_MIN_S || done->expires_in_s > VIVA_TOKEN_LIFE_MAX_S) return false;
    if (done->answer != VIVA_ANSWER_TOKEN || done->error_code != 0 || done->flags != 0) return false;
    return gap_is_zero(done);
}
