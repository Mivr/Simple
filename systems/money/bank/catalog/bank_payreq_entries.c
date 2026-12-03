#include "systems/money/bank/catalog/bank_catalog.h"

static const ev_field bank_payreq_added_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_added, request), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUESTS_MAX},
    {.name = "requested_by", .scalar = EV_U32, .offset = offsetof(bank_payreq_added, requested_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "amount_cents", .scalar = EV_I32, .offset = offsetof(bank_payreq_added, amount_cents), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUEST_MAX_CENTS},
    {.name = "due_day", .scalar = EV_I32, .offset = offsetof(bank_payreq_added, due_day), .count = 1,
     .bounded = true, .low = BANK_DAY_MIN, .high = BANK_DAY_MAX},
    {.name = "reason_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(bank_payreq_added, reason_len), .count = 1,
     .bounded = true, .low = 0, .high = BANK_REASON_MAX},
    {.name = "iban_len", .scalar = EV_U8, .offset = offsetof(bank_payreq_added, iban_len), .count = 1,
     .bounded = true, .low = BANK_IBAN_MIN, .high = BANK_IBAN_MAX},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(bank_payreq_added, text_missing), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "iban", .scalar = EV_CHAR, .offset = offsetof(bank_payreq_added, iban), .count = BANK_IBAN_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_added, reserved), .count = 2},
};

static const ev_field bank_payreq_reason_set_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_reason_set, request), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUESTS_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(bank_payreq_reason_set, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REASON_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(bank_payreq_reason_set, reserved), .count = 1},
};

static const ev_field bank_payreq_payment_marked_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_payment_marked, request), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUESTS_MAX},
    {.name = "marked_by", .scalar = EV_U32, .offset = offsetof(bank_payreq_payment_marked, marked_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "paid_day", .scalar = EV_I32, .offset = offsetof(bank_payreq_payment_marked, paid_day), .count = 1,
     .bounded = true, .low = BANK_DAY_MIN, .high = BANK_DAY_MAX},
    {.name = "paid_by", .scalar = EV_U8, .offset = offsetof(bank_payreq_payment_marked, paid_by), .count = 1,
     .bounded = true, .low = BANK_PAID_BY_PERSON, .high = BANK_PAID_BY_WALLET},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_payment_marked, reserved), .count = 3},
    {.name = "txn", .scalar = EV_U8, .offset = offsetof(bank_payreq_payment_marked, txn), .count = BANK_ID_BYTES},
};

static const ev_field bank_payreq_cancel_recorded_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_cancel_recorded, request), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUESTS_MAX},
    {.name = "cancelled_by", .scalar = EV_U32, .offset = offsetof(bank_payreq_cancel_recorded, cancelled_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field bank_payreq_rejected_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_rejected, request), .count = 1},
    {.name = "command", .scalar = EV_U16, .offset = offsetof(bank_payreq_rejected, command), .count = 1,
     .bounded = true, .low = 1, .high = BANK_PAYREQ_COMMANDS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(bank_payreq_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BANK_PAYREQ_REJECT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_rejected, reserved), .count = 9},
};

const ev_entry bank_payreq_added_entry = {
    .name = "bank.payreq_added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_added),
    .fields = bank_payreq_added_fields,
    .field_count = sizeof bank_payreq_added_fields / sizeof bank_payreq_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BANK_REASON_MAX};

const ev_entry bank_payreq_reason_set_entry = {
    .name = "bank.payreq_reason_set", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_reason_set),
    .fields = bank_payreq_reason_set_fields,
    .field_count = sizeof bank_payreq_reason_set_fields / sizeof bank_payreq_reason_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BANK_REASON_MAX};

const ev_entry bank_payreq_payment_marked_entry = {
    .name = "bank.payreq_payment_marked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_payment_marked),
    .fields = bank_payreq_payment_marked_fields,
    .field_count = sizeof bank_payreq_payment_marked_fields / sizeof bank_payreq_payment_marked_fields[0]};

const ev_entry bank_payreq_cancel_recorded_entry = {
    .name = "bank.payreq_cancel_recorded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_cancel_recorded),
    .fields = bank_payreq_cancel_recorded_fields,
    .field_count = sizeof bank_payreq_cancel_recorded_fields / sizeof bank_payreq_cancel_recorded_fields[0]};

const ev_entry bank_payreq_rejected_entry = {
    .name = "bank.payreq_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_rejected),
    .fields = bank_payreq_rejected_fields,
    .field_count = sizeof bank_payreq_rejected_fields / sizeof bank_payreq_rejected_fields[0]};
