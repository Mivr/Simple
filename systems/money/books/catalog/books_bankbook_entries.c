#include "systems/money/books/catalog/books_catalog.h"

static const ev_field books_bankbook_account_set_fields[] = {
    {.name = "account", .scalar = EV_U8, .offset = offsetof(books_bankbook_account_set, account), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_ACCOUNTS_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(books_bankbook_account_set, kind), .count = 1,
     .bounded = true, .low = BOOKS_ACCOUNT_BANK, .high = BOOKS_ACCOUNT_OTHER},
    {.name = "currency", .scalar = EV_U16, .offset = offsetof(books_bankbook_account_set, currency), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_CURRENCY_MAX},
    {.name = "opened_day", .scalar = EV_I32, .offset = offsetof(books_bankbook_account_set, opened_day), .count = 1},
    {.name = "closed_day", .scalar = EV_I32, .offset = offsetof(books_bankbook_account_set, closed_day), .count = 1},
    {.name = "iban_len", .scalar = EV_U8, .offset = offsetof(books_bankbook_account_set, iban_len), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_IBAN_MAX},
    {.name = "label_len", .scalar = EV_U8, .offset = offsetof(books_bankbook_account_set, label_len), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_LABEL_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED,
     .offset = offsetof(books_bankbook_account_set, reserved), .count = 1},
    {.name = "iban", .scalar = EV_CHAR, .offset = offsetof(books_bankbook_account_set, iban),
     .count = BOOKS_IBAN_MAX},
    {.name = "label", .scalar = EV_CHAR, .offset = offsetof(books_bankbook_account_set, label),
     .count = BOOKS_LABEL_MAX},
    {.name = "reserved2", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(books_bankbook_account_set, reserved2), .count = 2},
};

static const ev_field books_bankbook_statement_set_fields[] = {
    {.name = "statement", .scalar = EV_U16, .offset = offsetof(books_bankbook_statement_set, statement), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_STATEMENTS_MAX},
    {.name = "account", .scalar = EV_U8, .offset = offsetof(books_bankbook_statement_set, account), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_ACCOUNTS_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(books_bankbook_statement_set, source), .count = 1,
     .bounded = true, .low = BOOKS_STATEMENT_FILE, .high = BOOKS_STATEMENT_API},
    {.name = "from_day", .scalar = EV_I32, .offset = offsetof(books_bankbook_statement_set, from_day), .count = 1},
    {.name = "to_day", .scalar = EV_I32, .offset = offsetof(books_bankbook_statement_set, to_day), .count = 1},
    {.name = "file", .scalar = EV_U32, .offset = offsetof(books_bankbook_statement_set, file), .count = 1},
    {.name = "opening_cents", .scalar = EV_I64, .offset = offsetof(books_bankbook_statement_set, opening_cents),
     .count = 1},
    {.name = "closing_cents", .scalar = EV_I64, .offset = offsetof(books_bankbook_statement_set, closing_cents),
     .count = 1},
    {.name = "n_lines", .scalar = EV_U32, .offset = offsetof(books_bankbook_statement_set, n_lines), .count = 1},
    {.name = "source_file", .scalar = EV_U32, .offset = offsetof(books_bankbook_statement_set, source_file),
     .count = 1},
    {.name = "checksum", .scalar = EV_U8, .offset = offsetof(books_bankbook_statement_set, checksum),
     .count = BOOKS_CHECKSUM_BYTES},
    {.name = "void_reason", .scalar = EV_U8, .offset = offsetof(books_bankbook_statement_set, void_reason),
     .count = 1, .bounded = true, .low = 0, .high = BOOKS_VOID_OTHER},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(books_bankbook_statement_set, reserved), .count = 7},
};

static const ev_field books_bankbook_line_set_fields[] = {
    {.name = "line", .scalar = EV_U32, .offset = offsetof(books_bankbook_line_set, line), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_LINES_MAX},
    {.name = "statement", .scalar = EV_U16, .offset = offsetof(books_bankbook_line_set, statement), .count = 1},
    {.name = "account", .scalar = EV_U8, .offset = offsetof(books_bankbook_line_set, account), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(books_bankbook_line_set, kind), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_LINE_KIND_MAX},
    {.name = "booked_day", .scalar = EV_I32, .offset = offsetof(books_bankbook_line_set, booked_day), .count = 1},
    {.name = "value_day", .scalar = EV_I32, .offset = offsetof(books_bankbook_line_set, value_day), .count = 1},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(books_bankbook_line_set, amount_cents), .count = 1},
    {.name = "balance_cents", .scalar = EV_I64, .offset = offsetof(books_bankbook_line_set, balance_cents),
     .count = 1},
    {.name = "bank_ref", .scalar = EV_U8, .offset = offsetof(books_bankbook_line_set, bank_ref),
     .count = BOOKS_REF_BYTES},
    {.name = "rows", .scalar = EV_U16, .offset = offsetof(books_bankbook_line_set, rows), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(books_bankbook_line_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_LINE_FLAGS_ALL},
    {.name = "name_len", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(books_bankbook_line_set, name_len),
     .count = 1, .bounded = true, .low = 0, .high = BOOKS_NAME_MAX},
    {.name = "reference_len", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(books_bankbook_line_set, reference_len), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_REFERENCE_MAX},
    {.name = "party_account_len", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(books_bankbook_line_set, party_account_len), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_PARTY_ACCOUNT_MAX},
    {.name = "seq", .scalar = EV_U16, .offset = offsetof(books_bankbook_line_set, seq), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "subtype", .scalar = EV_U16, .offset = offsetof(books_bankbook_line_set, subtype), .count = 1},
    {.name = "void_reason", .scalar = EV_U8, .offset = offsetof(books_bankbook_line_set, void_reason), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_VOID_OTHER},
    {.name = "text_missing", .scalar = EV_U8, .offset = offsetof(books_bankbook_line_set, text_missing), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_LINE_TEXTS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_bankbook_line_set, reserved),
     .count = 12},
};

static const ev_field books_bankbook_text_set_fields[] = {
    {.name = "line", .scalar = EV_U32, .offset = offsetof(books_bankbook_text_set, line), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_LINES_MAX},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(books_bankbook_text_set, field), .count = 1,
     .bounded = true, .low = BOOKS_TEXT_NAME, .high = BOOKS_TEXT_PARTY_ACCOUNT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_bankbook_text_set, reserved),
     .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(books_bankbook_text_set, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_NAME_MAX},
};

static const ev_field books_bankbook_rejected_fields[] = {
    {.name = "id", .scalar = EV_U32, .offset = offsetof(books_bankbook_rejected, id), .count = 1},
    {.name = "day", .scalar = EV_I32, .offset = offsetof(books_bankbook_rejected, day), .count = 1},
    {.name = "request", .scalar = EV_U16, .offset = offsetof(books_bankbook_rejected, request), .count = 1,
     .bounded = true, .low = BOOKS_REQUEST_SET_ACCOUNT, .high = BOOKS_REQUEST_MONTHEND_REOPEN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_bankbook_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_BANKBOOK_REJECT_MAX},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(books_bankbook_rejected, field), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(books_bankbook_rejected, reserved),
     .count = 1},
};

static const ev_field books_bankbook_voided_fields[] = {
    {.name = "id", .scalar = EV_U32, .offset = offsetof(books_bankbook_voided, id), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_LINES_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(books_bankbook_voided, what), .count = 1,
     .bounded = true, .low = BOOKS_VOID_LINE, .high = BOOKS_VOID_STATEMENT},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_bankbook_voided, reason), .count = 1,
     .bounded = true, .low = BOOKS_VOID_DUPLICATE, .high = BOOKS_VOID_OTHER},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(books_bankbook_voided, reserved),
     .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(books_bankbook_voided, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved2", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(books_bankbook_voided, reserved2),
     .count = 1},
};

const ev_entry books_bankbook_account_set_entry = {
    .name = "books.bankbook_account_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_bankbook_account_set),
    .fields = books_bankbook_account_set_fields,
    .field_count = sizeof books_bankbook_account_set_fields / sizeof books_bankbook_account_set_fields[0]};

const ev_entry books_bankbook_statement_set_entry = {
    .name = "books.bankbook_statement_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_bankbook_statement_set),
    .fields = books_bankbook_statement_set_fields,
    .field_count = sizeof books_bankbook_statement_set_fields / sizeof books_bankbook_statement_set_fields[0]};

const ev_entry books_bankbook_line_set_entry = {
    .name = "books.bankbook_line_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_bankbook_line_set),
    .fields = books_bankbook_line_set_fields,
    .field_count = sizeof books_bankbook_line_set_fields / sizeof books_bankbook_line_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_LINE_TEXTS_MAX};

const ev_entry books_bankbook_text_set_entry = {
    .name = "books.bankbook_text_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_bankbook_text_set),
    .fields = books_bankbook_text_set_fields,
    .field_count = sizeof books_bankbook_text_set_fields / sizeof books_bankbook_text_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_NAME_MAX};

const ev_entry books_bankbook_rejected_entry = {
    .name = "books.bankbook_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_bankbook_rejected),
    .fields = books_bankbook_rejected_fields,
    .field_count = sizeof books_bankbook_rejected_fields / sizeof books_bankbook_rejected_fields[0]};

const ev_entry books_bankbook_voided_entry = {
    .name = "books.bankbook_voided", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_bankbook_voided),
    .fields = books_bankbook_voided_fields,
    .field_count = sizeof books_bankbook_voided_fields / sizeof books_bankbook_voided_fields[0]};
