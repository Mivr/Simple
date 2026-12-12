#include "lib/mod/signin/catalog/signin_catalog.h"

static const ev_field signin_issuer_fields[] = {
    {.name = "host_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(signin_issuer, host_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_HOST_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(signin_issuer, reserved), .count = SIGNIN_ISSUER_RESERVED_BYTES},
};

static const ev_field signin_keys_wanted_fields[] = {
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(signin_keys_wanted, reason), .count = 1,
     .bounded = true, .low = SIGNIN_UNKNOWN_KEY, .high = SIGNIN_NO_KEYS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(signin_keys_wanted, reserved), .count = SIGNIN_REASON_RESERVED_BYTES},
};

static const ev_field signin_fetch_now_fields[] = {
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(signin_fetch_now, reason), .count = 1,
     .bounded = true, .low = SIGNIN_MANUAL, .high = SIGNIN_MANUAL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(signin_fetch_now, reserved), .count = SIGNIN_REASON_RESERVED_BYTES},
};

static const ev_field signin_fetch_status_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(signin_fetch_status, call), .count = 1},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(signin_fetch_status, phase), .count = 1,
     .bounded = true, .low = SIGNIN_STARTED, .high = SIGNIN_ENDED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(signin_fetch_status, reason), .count = 1,
     .bounded = true, .low = SIGNIN_SCHEDULE, .high = SIGNIN_MANUAL},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(signin_fetch_status, outcome), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_OUTCOME_MAX},
    {.name = "keys", .scalar = EV_U8, .offset = offsetof(signin_fetch_status, keys), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_KEY_COUNT_MAX},
    {.name = "skipped", .scalar = EV_U8, .offset = offsetof(signin_fetch_status, skipped), .count = 1},
    {.name = "dropped", .scalar = EV_U8, .offset = offsetof(signin_fetch_status, dropped), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(signin_fetch_status, http_status), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_STATUS_MAX},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(signin_fetch_status, retry_after_s), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_RETRY_AFTER_MAX},
};

static const ev_field signin_keys_fetched_fields[] = {
    {.name = "issuer_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(signin_keys_fetched, issuer_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_HOST_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(signin_keys_fetched, reserved), .count = 1},
    {.name = "keys_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(signin_keys_fetched, keys_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_KEYS_MAX},
};

static const ev_field signin_hold_fields[] = {
    {.name = "slots", .scalar = EV_U8, .offset = offsetof(signin_hold, slots), .count = 1,
     .bounded = true, .low = 0, .high = SIGNIN_HOLD_SLOTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(signin_hold, reserved), .count = SIGNIN_HOLD_RESERVED_BYTES},
};

const ev_entry signin_issuer_entry = {
    .name = "signin.issuer", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(signin_issuer),
    .fields = signin_issuer_fields, .field_count = sizeof signin_issuer_fields / sizeof signin_issuer_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = SIGNIN_HOST_MAX};

const ev_entry signin_keys_wanted_entry = {
    .name = "signin.keys_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(signin_keys_wanted),
    .fields = signin_keys_wanted_fields, .field_count = sizeof signin_keys_wanted_fields / sizeof signin_keys_wanted_fields[0]};

const ev_entry signin_fetch_now_entry = {
    .name = "signin.fetch_now", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(signin_fetch_now),
    .fields = signin_fetch_now_fields, .field_count = sizeof signin_fetch_now_fields / sizeof signin_fetch_now_fields[0]};

const ev_entry signin_fetch_status_entry = {
    .name = "signin.fetch_status", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(signin_fetch_status),
    .fields = signin_fetch_status_fields, .field_count = sizeof signin_fetch_status_fields / sizeof signin_fetch_status_fields[0]};

const ev_entry signin_keys_fetched_entry = {
    .name = "signin.keys_fetched", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(signin_keys_fetched),
    .fields = signin_keys_fetched_fields, .field_count = sizeof signin_keys_fetched_fields / sizeof signin_keys_fetched_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = SIGNIN_KEYS_FETCHED_TAIL_MAX};

const ev_entry signin_hold_entry = {
    .name = "signin.hold", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(signin_hold),
    .fields = signin_hold_fields, .field_count = sizeof signin_hold_fields / sizeof signin_hold_fields[0]};

static const ev_entry *const signin_entries[] = {
    &signin_issuer_entry, &signin_keys_wanted_entry, &signin_fetch_now_entry, &signin_fetch_status_entry, &signin_keys_fetched_entry,
    &signin_hold_entry};

const ev_catalog signin_library = {
    .name = "signin",
    .scope = EV_SCOPE_LIBRARY,
    .entries = signin_entries,
    .entry_count = sizeof signin_entries / sizeof signin_entries[0],
};
