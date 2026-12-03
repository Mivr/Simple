#include "systems/venue/reservations/catalog/reservations_catalog.h"

static const ev_field reservations_core_fields[] = {
    {.name = "reservation", .scalar = EV_U8, .offset = offsetof(reservations_core, reservation), .count = RESERVATIONS_ID_BYTES},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(reservations_core, event), .count = RESERVATIONS_ID_BYTES},
    {.name = "table", .scalar = EV_CHAR, .offset = offsetof(reservations_core, table), .count = RESERVATIONS_TABLE_BYTES},
    {.name = "created_utc", .scalar = EV_I64, .offset = offsetof(reservations_core, created_utc), .count = 1},
    {.name = "updated_utc", .scalar = EV_I64, .offset = offsetof(reservations_core, updated_utc), .count = 1},
    {.name = "arrival_min", .scalar = EV_U16, .offset = offsetof(reservations_core, arrival_min), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_ARRIVAL_MIRROR_MAX},
    {.name = "party", .scalar = EV_U8, .offset = offsetof(reservations_core, party), .count = 1,
     .bounded = true, .low = 1, .high = RESERVATIONS_PARTY_MIRROR_MAX},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(reservations_core, status), .count = 1,
     .bounded = true, .low = RESERVATIONS_STATUS_ACTIVE, .high = RESERVATIONS_STATUS_CANCELLED},
    {.name = "lang", .scalar = EV_CHAR, .offset = offsetof(reservations_core, lang), .count = RESERVATIONS_LANG_BYTES},
    {.name = "texts", .scalar = EV_U8, .offset = offsetof(reservations_core, texts), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_TEXTS_ALL},
    {.name = "reserved_core", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(reservations_core, reserved_core), .count = 1},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_core, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_NAME_MAX},
    {.name = "phone_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_core, phone_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_PHONE_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_core, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_EMAIL_MAX},
    {.name = "notes_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_core, notes_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_NOTES_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_core, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(reservations_core, reserved), .count = 6},
};

static const ev_field reservations_cancelled_fields[] = {
    {.name = "reservation", .scalar = EV_U8, .offset = offsetof(reservations_cancelled, reservation), .count = RESERVATIONS_ID_BYTES},
    {.name = "cancelled_utc", .scalar = EV_I64, .offset = offsetof(reservations_cancelled, cancelled_utc), .count = 1},
};

static const ev_field reservations_removal_fields[] = {
    {.name = "reservation", .scalar = EV_U8, .offset = offsetof(reservations_removal, reservation), .count = RESERVATIONS_ID_BYTES},
};

static const ev_field reservations_text_set_fields[] = {
    {.name = "reservation", .scalar = EV_U8, .offset = offsetof(reservations_text_set, reservation), .count = RESERVATIONS_ID_BYTES},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(reservations_text_set, field), .count = 1,
     .bounded = true, .low = RESERVATIONS_FIELD_NAME, .high = RESERVATIONS_FIELD_REASON},
    {.name = "reserved_field", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(reservations_text_set, reserved_field), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(reservations_text_set, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_NOTES_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(reservations_text_set, reserved), .count = 1},
};

static const ev_field reservations_outside_fields[] = {
    {.name = "reservation", .scalar = EV_U8, .offset = offsetof(reservations_outside, reservation), .count = RESERVATIONS_ID_BYTES},
    {.name = "updated_utc", .scalar = EV_I64, .offset = offsetof(reservations_outside, updated_utc), .count = 1},
    {.name = "fields", .scalar = EV_U8, .offset = offsetof(reservations_outside, fields), .count = 1,
     .bounded = true, .low = 0, .high = RESERVATIONS_CHANGE_FIELDS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(reservations_outside, reserved), .count = 7},
};

const ev_entry reservations_put_entry = {
    .name = "reservations.put", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_core),
    .fields = reservations_core_fields, .field_count = sizeof reservations_core_fields / sizeof reservations_core_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RESERVATIONS_TEXTS_TAIL_MAX};

const ev_entry reservations_put_cancelled_entry = {
    .name = "reservations.put_cancelled", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_cancelled),
    .fields = reservations_cancelled_fields, .field_count = sizeof reservations_cancelled_fields / sizeof reservations_cancelled_fields[0]};

const ev_entry reservations_drop_entry = {
    .name = "reservations.drop", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_removal),
    .fields = reservations_removal_fields, .field_count = sizeof reservations_removal_fields / sizeof reservations_removal_fields[0]};

const ev_entry reservations_set_entry = {
    .name = "reservations.set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_core),
    .fields = reservations_core_fields, .field_count = sizeof reservations_core_fields / sizeof reservations_core_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RESERVATIONS_TEXTS_TAIL_MAX};

const ev_entry reservations_cancelled_at_entry = {
    .name = "reservations.cancelled_at", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_cancelled),
    .fields = reservations_cancelled_fields, .field_count = sizeof reservations_cancelled_fields / sizeof reservations_cancelled_fields[0]};

const ev_entry reservations_text_set_entry = {
    .name = "reservations.text_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_text_set),
    .fields = reservations_text_set_fields, .field_count = sizeof reservations_text_set_fields / sizeof reservations_text_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RESERVATIONS_NOTES_MAX};

const ev_entry reservations_removed_entry = {
    .name = "reservations.removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_removal),
    .fields = reservations_removal_fields, .field_count = sizeof reservations_removal_fields / sizeof reservations_removal_fields[0]};

const ev_entry reservations_changed_outside_entry = {
    .name = "reservations.changed_outside", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(reservations_outside),
    .fields = reservations_outside_fields, .field_count = sizeof reservations_outside_fields / sizeof reservations_outside_fields[0]};
