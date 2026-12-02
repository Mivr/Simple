#include "lib/mod/http/catalog/http_catalog.h"

static const ev_field http_received_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(http_received, conn), .count = 1},
    {.name = "check.present", .scalar = EV_U8, .offset = offsetof(http_received, check.present), .count = 1},
    {.name = "check.checked", .scalar = EV_U8, .offset = offsetof(http_received, check.checked), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_CHECKED_MAX},
    {.name = "check.verdict", .scalar = EV_U8, .offset = offsetof(http_received, check.verdict), .count = 1},
    {.name = "check.verdict_class", .scalar = EV_U8, .offset = offsetof(http_received, check.verdict_class), .count = 1},
    {.name = "check.mode", .scalar = EV_U8, .offset = offsetof(http_received, check.mode), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_MODE_MAX},
    {.name = "check.identity", .scalar = EV_U8, .offset = offsetof(http_received, check.identity), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_IDENTITY_MAX},
    {.name = "check.times", .scalar = EV_U8, .offset = offsetof(http_received, check.times), .count = 1},
    {.name = "check.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(http_received, check.reserved), .count = 1},
    {.name = "check.exp_utc", .scalar = EV_I64, .offset = offsetof(http_received, check.exp_utc), .count = 1},
    {.name = "check.nbf_utc", .scalar = EV_I64, .offset = offsetof(http_received, check.nbf_utc), .count = 1},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, path_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_PATH_MAX},
    {.name = "kid_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, kid_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_KID_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_EMAIL_MAX},
    {.name = "claim_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, claim_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_CLAIM_MAX},
    {.name = "version_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, version_bytes), .count = 1},
    {.name = "method_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, method_bytes), .count = 1},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_received, name_bytes), .count = 1},
    {.name = "verb", .scalar = EV_U8, .offset = offsetof(http_received, verb), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(http_received, reserved), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(http_received, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_BODY_MAX},
    {.name = "reserved_body", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(http_received, reserved_body), .count = 1},
};

static const ev_field http_refused_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(http_refused, conn), .count = 1},
    {.name = "check.present", .scalar = EV_U8, .offset = offsetof(http_refused, check.present), .count = 1},
    {.name = "check.checked", .scalar = EV_U8, .offset = offsetof(http_refused, check.checked), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_CHECKED_MAX},
    {.name = "check.verdict", .scalar = EV_U8, .offset = offsetof(http_refused, check.verdict), .count = 1},
    {.name = "check.verdict_class", .scalar = EV_U8, .offset = offsetof(http_refused, check.verdict_class), .count = 1},
    {.name = "check.mode", .scalar = EV_U8, .offset = offsetof(http_refused, check.mode), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_MODE_MAX},
    {.name = "check.identity", .scalar = EV_U8, .offset = offsetof(http_refused, check.identity), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_IDENTITY_MAX},
    {.name = "check.times", .scalar = EV_U8, .offset = offsetof(http_refused, check.times), .count = 1},
    {.name = "check.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(http_refused, check.reserved), .count = 1},
    {.name = "check.exp_utc", .scalar = EV_I64, .offset = offsetof(http_refused, check.exp_utc), .count = 1},
    {.name = "check.nbf_utc", .scalar = EV_I64, .offset = offsetof(http_refused, check.nbf_utc), .count = 1},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(http_refused, path_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_PATH_MAX},
    {.name = "status", .scalar = EV_U16, .offset = offsetof(http_refused, status), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(http_refused, reason), .count = 1,
     .bounded = true, .low = HTTP_REFUSED_FRAME, .high = HTTP_REFUSED_ENDPOINT},
    {.name = "kid_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(http_refused, kid_bytes), .count = 1,
     .bounded = true, .low = 0, .high = HTTP_KID_MAX},
    {.name = "verb", .scalar = EV_U8, .offset = offsetof(http_refused, verb), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(http_refused, reserved), .count = 1},
    {.name = "head_bytes", .scalar = EV_U32, .offset = offsetof(http_refused, head_bytes), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .offset = offsetof(http_refused, body_bytes), .count = 1},
};

static const ev_field http_closed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(http_closed, conn), .count = 1},
    {.name = "sent", .scalar = EV_U32, .offset = offsetof(http_closed, sent), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(http_closed, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(http_closed, reserved),
     .count = HTTP_CLOSED_RESERVED_BYTES},
};

const ev_entry http_received_entry = {
    .name = "http.received", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(http_received),
    .fields = http_received_fields, .field_count = sizeof http_received_fields / sizeof http_received_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = HTTP_RECEIVED_TAIL_MAX};

const ev_entry http_refused_entry = {
    .name = "http.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(http_refused),
    .fields = http_refused_fields, .field_count = sizeof http_refused_fields / sizeof http_refused_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = HTTP_REFUSED_TAIL_MAX};

const ev_entry http_closed_entry = {
    .name = "http.closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(http_closed),
    .fields = http_closed_fields, .field_count = sizeof http_closed_fields / sizeof http_closed_fields[0]};

static const ev_entry *const http_entries[] = {&http_received_entry, &http_refused_entry, &http_closed_entry};

const ev_catalog http_library = {
    .name = "http",
    .scope = EV_SCOPE_LIBRARY,
    .entries = http_entries,
    .entry_count = sizeof http_entries / sizeof http_entries[0],
};
