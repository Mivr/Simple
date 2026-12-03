#include "systems/money/bank/catalog/bank_catalog.h"

static const ev_field bank_payreq_request_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(bank_payreq_request, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(bank_payreq_request, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(bank_payreq_request, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(bank_payreq_request, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_request, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(bank_payreq_request, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(bank_payreq_request, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(bank_payreq_request, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(bank_payreq_request, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "amount_cents", .scalar = EV_I32, .offset = offsetof(bank_payreq_request, amount_cents), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUEST_MAX_CENTS},
    {.name = "due_day", .scalar = EV_I32, .offset = offsetof(bank_payreq_request, due_day), .count = 1,
     .bounded = true, .low = BANK_DAY_MIN, .high = BANK_DAY_MAX},
    {.name = "reason_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(bank_payreq_request, reason_len), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REASON_MAX},
    {.name = "iban_len", .scalar = EV_U8, .offset = offsetof(bank_payreq_request, iban_len), .count = 1,
     .bounded = true, .low = BANK_IBAN_MIN, .high = BANK_IBAN_MAX},
    {.name = "invoice_count", .scalar = EV_U8, .offset = offsetof(bank_payreq_request, invoice_count), .count = 1,
     .bounded = true, .low = 0, .high = BANK_INVOICES_MAX},
    {.name = "iban", .scalar = EV_CHAR, .offset = offsetof(bank_payreq_request, iban), .count = BANK_IBAN_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_request, reserved), .count = 2},
    {.name = "invoices", .scalar = EV_U32, .offset = offsetof(bank_payreq_request, invoices), .count = BANK_INVOICES_MAX},
};

static const ev_field bank_payreq_mark_paid_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(bank_payreq_mark_paid, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(bank_payreq_mark_paid, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(bank_payreq_mark_paid, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(bank_payreq_mark_paid, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_mark_paid, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(bank_payreq_mark_paid, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(bank_payreq_mark_paid, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(bank_payreq_mark_paid, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(bank_payreq_mark_paid, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_mark_paid, request), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUESTS_MAX},
    {.name = "paid_day", .scalar = EV_I32, .offset = offsetof(bank_payreq_mark_paid, paid_day), .count = 1,
     .bounded = true, .low = BANK_DAY_MIN, .high = BANK_DAY_MAX},
};

static const ev_field bank_payreq_cancel_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(bank_payreq_cancel, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(bank_payreq_cancel, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(bank_payreq_cancel, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(bank_payreq_cancel, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(bank_payreq_cancel, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(bank_payreq_cancel, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(bank_payreq_cancel, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(bank_payreq_cancel, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(bank_payreq_cancel, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(bank_payreq_cancel, request), .count = 1,
     .bounded = true, .low = 1, .high = BANK_REQUESTS_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(bank_payreq_cancel, reserved), .count = 1},
};

const ev_entry bank_payreq_request_entry = {
    .name = "bank.payreq_request", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_request),
    .fields = bank_payreq_request_fields,
    .field_count = sizeof bank_payreq_request_fields / sizeof bank_payreq_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BANK_REASON_MAX};

const ev_entry bank_payreq_mark_paid_entry = {
    .name = "bank.payreq_mark_paid", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_mark_paid),
    .fields = bank_payreq_mark_paid_fields,
    .field_count = sizeof bank_payreq_mark_paid_fields / sizeof bank_payreq_mark_paid_fields[0]};

const ev_entry bank_payreq_cancel_entry = {
    .name = "bank.payreq_cancel", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(bank_payreq_cancel),
    .fields = bank_payreq_cancel_fields,
    .field_count = sizeof bank_payreq_cancel_fields / sizeof bank_payreq_cancel_fields[0]};
