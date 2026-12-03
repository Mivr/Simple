#include "systems/venue/reservations/catalog/reservations_catalog.h"

static const ev_field reservations_outcome_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(reservations_outcome, change), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(reservations_outcome, kind), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_KIND_BOOK},
    {.name = "fields", .scalar = EV_U8, .offset = offsetof(reservations_outcome, fields), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_CHANGE_FIELDS_ALL},
    {.name = "texts", .scalar = EV_U8, .offset = offsetof(reservations_outcome, texts), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_TEXTS_ALL},
    {.name = "applies", .scalar = EV_U8, .offset = offsetof(reservations_outcome, applies), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "resv", .scalar = EV_U8, .offset = offsetof(reservations_outcome, resv), .count = RESERVATIONS_ID_BYTES},
    {.name = "reason", .scalar = EV_CHAR, .offset = offsetof(reservations_outcome, reason), .count = RESERVATIONS_OUTCOME_REASON_BYTES},
};

static const ev_field reservations_requested_fields[] = {
    {.name = "resv", .scalar = EV_U8, .offset = offsetof(reservations_requested, resv), .count = RESERVATIONS_ID_BYTES},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(reservations_requested, event), .count = RESERVATIONS_ID_BYTES},
    {.name = "table", .scalar = EV_CHAR, .offset = offsetof(reservations_requested, table), .count = RESERVATIONS_TABLE_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(reservations_requested, person), .count = 1},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(reservations_requested, change), .count = 1},
    {.name = "arrival_min", .scalar = EV_U16, .offset = offsetof(reservations_requested, arrival_min), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_ARRIVAL_LOCAL_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(reservations_requested, kind), .count = 1,
     .bounded = true, .low = RESERVATIONS_KIND_UPDATE, .high = RESERVATIONS_KIND_BOOK},
    {.name = "fields", .scalar = EV_U8, .offset = offsetof(reservations_requested, fields), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_CHANGE_FIELDS_ALL},
    {.name = "party", .scalar = EV_U8, .offset = offsetof(reservations_requested, party), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_PARTY_MAX},
    {.name = "texts", .scalar = EV_U8, .offset = offsetof(reservations_requested, texts), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_TEXTS_ALL},
    {.name = "lang", .scalar = EV_CHAR, .offset = offsetof(reservations_requested, lang), .count = RESERVATIONS_LANG_BYTES},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_requested, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_NAME_MAX},
    {.name = "phone_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_requested, phone_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_PHONE_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_requested, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_EMAIL_MAX},
    {.name = "notes_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_requested, notes_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_NOTES_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_requested, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(reservations_requested, reserved), .count = 6},
};

static const ev_field reservations_forgotten_fields[] = {
    {.name = "change", .scalar = EV_U32, .offset = offsetof(reservations_forgotten, change), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(reservations_forgotten, reserved), .count = 1},
};

static const ev_field reservations_rejected_fields[] = {
    {.name = "reservation", .scalar = EV_U8, .offset = offsetof(reservations_rejected, reservation), .count = RESERVATIONS_ID_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(reservations_rejected, change), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(reservations_rejected, command), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_COMMAND_FAIL},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(reservations_rejected, reason), .count = 1,
     .bounded = true, .low = RESERVATIONS_REJECT_FULL, .high = RESERVATIONS_REJECT_NOT_READY},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(reservations_rejected, field), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_FIELD_REASON},
};

const ev_entry reservations_apply_entry = {
    .name = "reservations.apply", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_outcome),
    .fields = reservations_outcome_fields, .field_count = sizeof reservations_outcome_fields / sizeof reservations_outcome_fields[0]};

const ev_entry reservations_fail_entry = {
    .name = "reservations.fail", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_outcome),
    .fields = reservations_outcome_fields, .field_count = sizeof reservations_outcome_fields / sizeof reservations_outcome_fields[0]};

const ev_entry reservations_requested_entry = {
    .name = "reservations.requested", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_requested),
    .fields = reservations_requested_fields, .field_count = sizeof reservations_requested_fields / sizeof reservations_requested_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RESERVATIONS_TEXTS_TAIL_MAX};

const ev_entry reservations_applied_entry = {
    .name = "reservations.applied", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_outcome),
    .fields = reservations_outcome_fields, .field_count = sizeof reservations_outcome_fields / sizeof reservations_outcome_fields[0]};

const ev_entry reservations_failed_entry = {
    .name = "reservations.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_outcome),
    .fields = reservations_outcome_fields, .field_count = sizeof reservations_outcome_fields / sizeof reservations_outcome_fields[0]};

const ev_entry reservations_change_forgotten_entry = {
    .name = "reservations.change_forgotten", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_forgotten),
    .fields = reservations_forgotten_fields, .field_count = sizeof reservations_forgotten_fields / sizeof reservations_forgotten_fields[0]};

const ev_entry reservations_rejected_entry = {
    .name = "reservations.rejected", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_rejected),
    .fields = reservations_rejected_fields, .field_count = sizeof reservations_rejected_fields / sizeof reservations_rejected_fields[0]};
