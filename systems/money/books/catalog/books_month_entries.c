#include "systems/money/books/catalog/books_catalog.h"

static const ev_field books_recon_member_added_fields[] = {
    {.name = "match", .scalar = EV_U32, .offset = offsetof(books_recon_member_added, match), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_MATCHES_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(books_recon_member_added, kind), .count = 1,
     .bounded = true, .low = BOOKS_MEMBER_LINE, .high = BOOKS_MEMBER_REASON},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_recon_member_added, reason), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_REASON_MAX},
    {.name = "undocumented", .scalar = EV_U8, .offset = offsetof(books_recon_member_added, undocumented), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_UNDOCUMENTED_MAX},
    {.name = "note_len", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(books_recon_member_added, note_len), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_NOTE_MAX},
    {.name = "ref", .scalar = EV_U32, .offset = offsetof(books_recon_member_added, ref), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_recon_member_added, person), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(books_recon_member_added, night), .count = 1},
    {.name = "payee", .scalar = EV_U32, .offset = offsetof(books_recon_member_added, payee), .count = 1},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(books_recon_member_added, amount_cents),
     .count = 1},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(books_recon_member_added, text_missing), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_recon_member_added, reserved),
     .count = 7},
};

static const ev_field books_recon_dissolved_fields[] = {
    {.name = "match", .scalar = EV_U32, .offset = offsetof(books_recon_dissolved, match), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_MATCHES_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_recon_dissolved, person), .count = 1},
    {.name = "reason_len", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(books_recon_dissolved, reason_len), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_NOTE_MAX},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(books_recon_dissolved, text_missing), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_recon_dissolved, reserved),
     .count = 6},
};

static const ev_field books_recon_text_set_fields[] = {
    {.name = "match", .scalar = EV_U32, .offset = offsetof(books_recon_text_set, match), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_MATCHES_MAX},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(books_recon_text_set, field), .count = 1,
     .bounded = true, .low = BOOKS_RECON_TEXT_NOTE, .high = BOOKS_RECON_TEXT_DISSOLVE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_recon_text_set, reserved),
     .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(books_recon_text_set, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_NOTE_MAX},
};

static const ev_field books_recon_rejected_fields[] = {
    {.name = "match", .scalar = EV_U32, .offset = offsetof(books_recon_rejected, match), .count = 1},
    {.name = "ref", .scalar = EV_U32, .offset = offsetof(books_recon_rejected, ref), .count = 1},
    {.name = "request", .scalar = EV_U16, .offset = offsetof(books_recon_rejected, request), .count = 1,
     .bounded = true, .low = BOOKS_REQUEST_SET_ACCOUNT, .high = BOOKS_REQUEST_MONTHEND_REOPEN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_recon_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_RECON_REJECT_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(books_recon_rejected, kind), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(books_recon_rejected, reserved),
     .count = 1},
};

static const ev_field books_fiscal_device_set_fields[] = {
    {.name = "device", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, device), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_DEVICES_MAX},
    {.name = "register_kind", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, register_kind), .count = 1,
     .bounded = true, .low = BOOKS_REGISTER_DOOR, .high = BOOKS_REGISTER_OTHER},
    {.name = "pos_register", .scalar = EV_U16, .offset = offsetof(books_fiscal_device_set, pos_register), .count = 1},
    {.name = "from_day", .scalar = EV_I32, .offset = offsetof(books_fiscal_device_set, from_day), .count = 1},
    {.name = "to_day", .scalar = EV_I32, .offset = offsetof(books_fiscal_device_set, to_day), .count = 1},
    {.name = "serial_len", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, serial_len), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_SERIAL_MAX},
    {.name = "memory_len", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, memory_len), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_MEMORY_MAX},
    {.name = "label_len", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, label_len), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_DEVICE_LABEL_MAX},
    {.name = "vendor", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, vendor), .count = 1,
     .bounded = true, .low = BOOKS_VENDOR_DATECS, .high = BOOKS_VENDOR_OTHER},
    {.name = "serial", .scalar = EV_CHAR, .offset = offsetof(books_fiscal_device_set, serial),
     .count = BOOKS_SERIAL_MAX},
    {.name = "memory", .scalar = EV_CHAR, .offset = offsetof(books_fiscal_device_set, memory),
     .count = BOOKS_MEMORY_MAX},
    {.name = "label", .scalar = EV_CHAR, .offset = offsetof(books_fiscal_device_set, label),
     .count = BOOKS_DEVICE_LABEL_MAX},
    {.name = "mirror", .scalar = EV_U8, .offset = offsetof(books_fiscal_device_set, mirror), .count = 1,
     .bounded = true, .low = BOOKS_MIRROR_POS, .high = BOOKS_MIRROR_NONE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_fiscal_device_set, reserved),
     .count = 7},
};

static const ev_field books_fiscal_report_set_fields[] = {
    {.name = "device", .scalar = EV_U8, .offset = offsetof(books_fiscal_report_set, device), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_DEVICES_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(books_fiscal_report_set, kind), .count = 1,
     .bounded = true, .low = BOOKS_REPORT_PAYMENTS, .high = BOOKS_REPORT_VAT},
    {.name = "currency", .scalar = EV_U16, .offset = offsetof(books_fiscal_report_set, currency), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_CURRENCY_MAX},
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_fiscal_report_set, month_day), .count = 1},
    {.name = "file", .scalar = EV_U32, .offset = offsetof(books_fiscal_report_set, file), .count = 1},
    {.name = "first_z", .scalar = EV_U32, .offset = offsetof(books_fiscal_report_set, first_z), .count = 1},
    {.name = "last_z", .scalar = EV_U32, .offset = offsetof(books_fiscal_report_set, last_z), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(books_fiscal_report_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_REPORT_FLAGS_ALL},
    {.name = "review", .scalar = EV_U8, .offset = offsetof(books_fiscal_report_set, review), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_REVIEW_ALL},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(books_fiscal_report_set, source), .count = 1,
     .bounded = true, .low = BOOKS_REPORT_PRINTED, .high = BOOKS_REPORT_ZSUM},
    {.name = "z_count", .scalar = EV_U8, .offset = offsetof(books_fiscal_report_set, z_count), .count = 1},
    {.name = "amounts", .scalar = EV_I64, .offset = offsetof(books_fiscal_report_set, amounts),
     .count = BOOKS_AMOUNTS},
    {.name = "rates", .scalar = EV_U16, .offset = offsetof(books_fiscal_report_set, rates), .count = BOOKS_RATES,
     .bounded = true, .low = 0, .high = BOOKS_RATE_MAX},
};

static const ev_field books_fiscal_rejected_fields[] = {
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_fiscal_rejected, month_day), .count = 1},
    {.name = "request", .scalar = EV_U16, .offset = offsetof(books_fiscal_rejected, request), .count = 1,
     .bounded = true, .low = BOOKS_REQUEST_SET_ACCOUNT, .high = BOOKS_REQUEST_MONTHEND_REOPEN},
    {.name = "device", .scalar = EV_U8, .offset = offsetof(books_fiscal_rejected, device), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(books_fiscal_rejected, kind), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_fiscal_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_FISCAL_REJECT_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(books_fiscal_rejected, source), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_fiscal_rejected, reserved),
     .count = 6},
};

static const ev_field books_monthend_marked_fields[] = {
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_monthend_marked, month_day), .count = 1},
    {.name = "item", .scalar = EV_U8, .offset = offsetof(books_monthend_marked, item), .count = 1,
     .bounded = true, .low = BOOKS_ITEM_STATEMENTS, .high = BOOKS_ITEM_PACKAGE_SENT},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(books_monthend_marked, action), .count = 1,
     .bounded = true, .low = BOOKS_MARK_CONFIRM, .high = BOOKS_MARK_WITHDRAW},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(books_monthend_marked, subject), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_ACCOUNTS_MAX},
    {.name = "report", .scalar = EV_U8, .offset = offsetof(books_monthend_marked, report), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_REPORT_VAT},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_monthend_marked, person), .count = 1},
    {.name = "reserved2", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(books_monthend_marked, reserved2),
     .count = 1},
    {.name = "note", .scalar = EV_CHAR, .offset = offsetof(books_monthend_marked, note),
     .count = BOOKS_MARK_NOTE_MAX},
};

static const ev_field books_monthend_closed_fields[] = {
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_monthend_closed, month_day), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_monthend_closed, person), .count = 1},
    {.name = "figures.bank_net_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.bank_net_cents), .count = 1},
    {.name = "figures.cash_net_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.cash_net_cents), .count = 1},
    {.name = "figures.invoices_euro_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.invoices_euro_cents), .count = 1},
    {.name = "figures.receipts_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.receipts_cents), .count = 1},
    {.name = "figures.fiscal_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.fiscal_cents), .count = 1},
    {.name = "figures.undocumented_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.undocumented_cents), .count = 1},
    {.name = "figures.shift_pay_cents", .scalar = EV_I64,
     .offset = offsetof(books_monthend_closed, figures.shift_pay_cents), .count = 1},
};

static const ev_field books_monthend_reopened_fields[] = {
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_monthend_reopened, month_day), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_monthend_reopened, person), .count = 1},
    {.name = "note", .scalar = EV_CHAR, .offset = offsetof(books_monthend_reopened, note),
     .count = BOOKS_REOPEN_NOTE_MAX},
};

static const ev_field books_monthend_class_set_fields[] = {
    {.name = "eik", .scalar = EV_CHAR, .offset = offsetof(books_monthend_class_set, eik), .count = BOOKS_EIK_MAX},
    {.name = "supplier_class", .scalar = EV_U8, .offset = offsetof(books_monthend_class_set, supplier_class),
     .count = 1, .bounded = true, .low = 0, .high = BOOKS_CLASS_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED,
     .offset = offsetof(books_monthend_class_set, reserved), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_monthend_class_set, person), .count = 1},
    {.name = "reserved2", .scalar = EV_U32, .role = EV_RESERVED,
     .offset = offsetof(books_monthend_class_set, reserved2), .count = 1},
};

static const ev_field books_monthend_rejected_fields[] = {
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_monthend_rejected, month_day), .count = 1},
    {.name = "request", .scalar = EV_U16, .offset = offsetof(books_monthend_rejected, request), .count = 1,
     .bounded = true, .low = BOOKS_REQUEST_SET_ACCOUNT, .high = BOOKS_REQUEST_MONTHEND_REOPEN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_monthend_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_MONTHEND_REJECT_MAX},
    {.name = "item", .scalar = EV_U8, .offset = offsetof(books_monthend_rejected, item), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_monthend_rejected, reserved),
     .count = 8},
};

const ev_entry books_recon_member_added_entry = {
    .name = "books.recon_member_added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_recon_member_added),
    .fields = books_recon_member_added_fields,
    .field_count = sizeof books_recon_member_added_fields / sizeof books_recon_member_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_NOTE_MAX};

const ev_entry books_recon_dissolved_entry = {
    .name = "books.recon_dissolved", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_recon_dissolved),
    .fields = books_recon_dissolved_fields,
    .field_count = sizeof books_recon_dissolved_fields / sizeof books_recon_dissolved_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_NOTE_MAX};

const ev_entry books_recon_text_set_entry = {
    .name = "books.recon_text_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_recon_text_set),
    .fields = books_recon_text_set_fields,
    .field_count = sizeof books_recon_text_set_fields / sizeof books_recon_text_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_NOTE_MAX};

const ev_entry books_recon_rejected_entry = {
    .name = "books.recon_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_recon_rejected),
    .fields = books_recon_rejected_fields,
    .field_count = sizeof books_recon_rejected_fields / sizeof books_recon_rejected_fields[0]};

const ev_entry books_fiscal_device_set_entry = {
    .name = "books.fiscal_device_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_fiscal_device_set),
    .fields = books_fiscal_device_set_fields,
    .field_count = sizeof books_fiscal_device_set_fields / sizeof books_fiscal_device_set_fields[0]};

const ev_entry books_fiscal_report_set_entry = {
    .name = "books.fiscal_report_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_fiscal_report_set),
    .fields = books_fiscal_report_set_fields,
    .field_count = sizeof books_fiscal_report_set_fields / sizeof books_fiscal_report_set_fields[0]};

const ev_entry books_fiscal_rejected_entry = {
    .name = "books.fiscal_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_fiscal_rejected),
    .fields = books_fiscal_rejected_fields,
    .field_count = sizeof books_fiscal_rejected_fields / sizeof books_fiscal_rejected_fields[0]};

const ev_entry books_monthend_marked_entry = {
    .name = "books.monthend_marked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_monthend_marked),
    .fields = books_monthend_marked_fields,
    .field_count = sizeof books_monthend_marked_fields / sizeof books_monthend_marked_fields[0]};

const ev_entry books_monthend_closed_entry = {
    .name = "books.monthend_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_monthend_closed),
    .fields = books_monthend_closed_fields,
    .field_count = sizeof books_monthend_closed_fields / sizeof books_monthend_closed_fields[0]};

const ev_entry books_monthend_reopened_entry = {
    .name = "books.monthend_reopened", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_monthend_reopened),
    .fields = books_monthend_reopened_fields,
    .field_count = sizeof books_monthend_reopened_fields / sizeof books_monthend_reopened_fields[0]};

const ev_entry books_monthend_class_set_entry = {
    .name = "books.monthend_class_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_monthend_class_set),
    .fields = books_monthend_class_set_fields,
    .field_count = sizeof books_monthend_class_set_fields / sizeof books_monthend_class_set_fields[0]};

const ev_entry books_monthend_rejected_entry = {
    .name = "books.monthend_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_monthend_rejected),
    .fields = books_monthend_rejected_fields,
    .field_count = sizeof books_monthend_rejected_fields / sizeof books_monthend_rejected_fields[0]};
