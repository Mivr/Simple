#include "systems/money/invoices/catalog/invoices_catalog.h"

static const ev_field invoices_file_added_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_file_added, invoice), .count = 1, .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "size", .scalar = EV_U32, .offset = offsetof(invoices_file_added, size), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "modified_utc", .scalar = EV_I64, .offset = offsetof(invoices_file_added, modified_utc), .count = 1,
     .bounded = true, .low = 0, .high = 4102444799LL},
    {.name = "checksum", .scalar = EV_U8, .offset = offsetof(invoices_file_added, checksum), .count = INVOICES_CHECKSUM_BYTES},
    {.name = "path_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_file_added, path_len), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_PATH_MAX},
    {.name = "drive_id_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_file_added, drive_id_len), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_DRIVE_ID_MAX},
    {.name = "mime", .scalar = EV_U8, .offset = offsetof(invoices_file_added, mime), .count = 1,
     .bounded = true, .low = INVOICES_MIME_PDF, .high = INVOICES_MIME_OTHER},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(invoices_file_added, text_missing), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_MISSING_FILE_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_file_added, reserved), .count = 2},
};

static const ev_field invoices_text_set_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_text_set, invoice), .count = 1, .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_text_set, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_PATH_MAX},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(invoices_text_set, field), .count = 1, .bounded = true, .low = 1, .high = INVOICES_TEXT_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_text_set, reserved), .count = 1},
};

static const ev_field invoices_marked_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_marked, invoice), .count = 1, .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(invoices_marked, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "note_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_marked, note_len), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_NOTE_MAX},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(invoices_marked, text_missing), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_marked, reserved), .count = 5},
};

static const ev_field invoices_payment_set_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_payment_set, invoice), .count = 1, .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "reference", .scalar = EV_U32, .offset = offsetof(invoices_payment_set, reference), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(invoices_payment_set, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "note_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_payment_set, note_len), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_NOTE_MAX},
    {.name = "paid_by", .scalar = EV_U8, .offset = offsetof(invoices_payment_set, paid_by), .count = 1,
     .bounded = true, .low = INVOICES_PAID_BY_NONE, .high = INVOICES_PAID_ELSEWHERE},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(invoices_payment_set, text_missing), .count = 1, .bounded = true, .low = 0, .high = 1},
};

static const ev_field invoices_rejected_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_rejected, invoice), .count = 1},
    {.name = "reference", .scalar = EV_U32, .offset = offsetof(invoices_rejected, reference), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(invoices_rejected, command), .count = 1, .bounded = true, .low = 1, .high = INVOICES_COMMANDS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(invoices_rejected, reason), .count = 1, .bounded = true, .low = 1, .high = INVOICES_REJECT_MAX},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(invoices_rejected, field), .count = 1, .bounded = true, .low = 0, .high = INVOICES_TEXT_FIELD_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(invoices_rejected, reserved), .count = 1},
};

const ev_entry invoices_file_added_entry = {
    .name = "invoices.file_added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_file_added),
    .fields = invoices_file_added_fields,
    .field_count = sizeof invoices_file_added_fields / sizeof invoices_file_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_PATH_MAX + INVOICES_DRIVE_ID_MAX};

const ev_entry invoices_text_set_entry = {
    .name = "invoices.text_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_text_set),
    .fields = invoices_text_set_fields,
    .field_count = sizeof invoices_text_set_fields / sizeof invoices_text_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_PATH_MAX};

const ev_entry invoices_marked_entry = {
    .name = "invoices.marked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_marked),
    .fields = invoices_marked_fields,
    .field_count = sizeof invoices_marked_fields / sizeof invoices_marked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_NOTE_MAX};

const ev_entry invoices_payment_set_entry = {
    .name = "invoices.payment_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_payment_set),
    .fields = invoices_payment_set_fields,
    .field_count = sizeof invoices_payment_set_fields / sizeof invoices_payment_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_NOTE_MAX};

const ev_entry invoices_rejected_entry = {
    .name = "invoices.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_rejected),
    .fields = invoices_rejected_fields,
    .field_count = sizeof invoices_rejected_fields / sizeof invoices_rejected_fields[0]};
