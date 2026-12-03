#include "systems/money/invoices/catalog/invoices_catalog.h"

static const ev_field invoices_link_payment_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(invoices_link_payment, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(invoices_link_payment, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(invoices_link_payment, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(invoices_link_payment, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_link_payment, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(invoices_link_payment, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(invoices_link_payment, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(invoices_link_payment, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(invoices_link_payment, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_link_payment, invoice), .count = 1, .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "entry", .scalar = EV_U32, .offset = offsetof(invoices_link_payment, entry), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LEDGER_ENTRY_MAX},
    {.name = "note_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_link_payment, note_len), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_NOTE_MAX},
    {.name = "paid_by", .scalar = EV_U8, .offset = offsetof(invoices_link_payment, paid_by), .count = 1,
     .bounded = true, .low = INVOICES_PAID_BY_LEDGER, .high = INVOICES_PAID_ELSEWHERE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_link_payment, reserved), .count = 5},
};

static const ev_field invoices_unlink_payment_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(invoices_unlink_payment, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(invoices_unlink_payment, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(invoices_unlink_payment, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(invoices_unlink_payment, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_unlink_payment, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(invoices_unlink_payment, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(invoices_unlink_payment, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(invoices_unlink_payment, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(invoices_unlink_payment, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_unlink_payment, invoice), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(invoices_unlink_payment, reserved), .count = 1},
};

static const ev_field invoices_mark_not_invoice_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(invoices_mark_not_invoice, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(invoices_mark_not_invoice, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(invoices_mark_not_invoice, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(invoices_mark_not_invoice, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_mark_not_invoice, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(invoices_mark_not_invoice, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(invoices_mark_not_invoice, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(invoices_mark_not_invoice, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(invoices_mark_not_invoice, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_mark_not_invoice, invoice), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "note_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_mark_not_invoice, note_len), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_NOTE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_mark_not_invoice, reserved), .count = 2},
};

static const ev_field invoices_set_payment_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_set_payment, invoice), .count = 1, .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "reference", .scalar = EV_U32, .offset = offsetof(invoices_set_payment, reference), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(invoices_set_payment, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "note_len", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_set_payment, note_len), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_NOTE_MAX},
    {.name = "paid_by", .scalar = EV_U8, .offset = offsetof(invoices_set_payment, paid_by), .count = 1,
     .bounded = true, .low = INVOICES_PAID_BY_NONE, .high = INVOICES_PAID_ELSEWHERE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_set_payment, reserved), .count = 1},
};

const ev_entry invoices_link_payment_entry = {
    .name = "invoices.link_payment", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_link_payment),
    .fields = invoices_link_payment_fields,
    .field_count = sizeof invoices_link_payment_fields / sizeof invoices_link_payment_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_NOTE_MAX};

const ev_entry invoices_unlink_payment_entry = {
    .name = "invoices.unlink_payment", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_unlink_payment),
    .fields = invoices_unlink_payment_fields,
    .field_count = sizeof invoices_unlink_payment_fields / sizeof invoices_unlink_payment_fields[0]};

const ev_entry invoices_mark_not_invoice_entry = {
    .name = "invoices.mark_not_invoice", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_mark_not_invoice),
    .fields = invoices_mark_not_invoice_fields,
    .field_count = sizeof invoices_mark_not_invoice_fields / sizeof invoices_mark_not_invoice_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_NOTE_MAX};

const ev_entry invoices_set_payment_entry = {
    .name = "invoices.set_payment", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_set_payment),
    .fields = invoices_set_payment_fields,
    .field_count = sizeof invoices_set_payment_fields / sizeof invoices_set_payment_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_NOTE_MAX};
