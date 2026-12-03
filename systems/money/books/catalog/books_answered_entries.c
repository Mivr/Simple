#include "systems/money/books/catalog/books_catalog.h"

static const ev_field books_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(books_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(books_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(books_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(books_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(books_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(books_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(books_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(books_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "money_cents", .scalar = EV_I64, .offset = offsetof(books_answered, money_cents), .count = 1},
    {.name = "explained_cents", .scalar = EV_I64, .offset = offsetof(books_answered, explained_cents), .count = 1},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(books_answered, amount_cents), .count = 1},
    {.name = "month_day", .scalar = EV_I32, .offset = offsetof(books_answered, month_day), .count = 1, .bounded = true, .low = 0, .high = BOOKS_DAY_MAX},
    {.name = "from_day", .scalar = EV_I32, .offset = offsetof(books_answered, from_day), .count = 1, .bounded = true, .low = 0, .high = BOOKS_DAY_MAX},
    {.name = "to_day", .scalar = EV_I32, .offset = offsetof(books_answered, to_day), .count = 1, .bounded = true, .low = 0, .high = BOOKS_DAY_MAX},
    {.name = "ready_day", .scalar = EV_I32, .offset = offsetof(books_answered, ready_day), .count = 1, .bounded = true, .low = 0, .high = BOOKS_DAY_MAX},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(books_answered, offset), .count = 1, .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "subject", .scalar = EV_U32, .offset = offsetof(books_answered, subject), .count = 1},
    {.name = "match", .scalar = EV_U32, .offset = offsetof(books_answered, match), .count = 1},
    {.name = "item", .scalar = EV_U32, .offset = offsetof(books_answered, item), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(books_answered, count), .count = 1},
    {.name = "reopens", .scalar = EV_U32, .offset = offsetof(books_answered, reopens), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(books_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_ANSWERED_TEXT_MAX},
    {.name = "not_ready", .scalar = EV_U16, .offset = offsetof(books_answered, not_ready), .count = 1, .bounded = true, .low = 0, .high = BOOKS_ITEMS_ALL},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(books_answered, outcome), .count = 1,
     .bounded = true, .low = BOOKS_OUTCOME_READ, .high = BOOKS_OUTCOME_BROKEN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_answered, reason), .count = 1},
    {.name = "refusal", .scalar = EV_U8, .offset = offsetof(books_answered, refusal), .count = 1},
    {.name = "account", .scalar = EV_U8, .offset = offsetof(books_answered, account), .count = 1, .bounded = true, .low = 0, .high = BOOKS_ACCOUNTS_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(books_answered, source), .count = 1, .bounded = true, .low = 0, .high = BOOKS_FROM_CASH},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(books_answered, status), .count = 1, .bounded = true, .low = 0, .high = BOOKS_STATUS_ALL},
    {.name = "month_given", .scalar = EV_U8, .offset = offsetof(books_answered, month_given), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "added", .scalar = EV_U8, .offset = offsetof(books_answered, added), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "item_kind", .scalar = EV_U8, .offset = offsetof(books_answered, item_kind), .count = 1, .bounded = true, .low = 0, .high = BOOKS_MEMBER_REASON},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(books_answered, what), .count = 1, .bounded = true, .low = 0, .high = BOOKS_VOID_STATEMENT},
    {.name = "checklist_item", .scalar = EV_U8, .offset = offsetof(books_answered, checklist_item), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_ITEM_PACKAGE_SENT},
    {.name = "mark", .scalar = EV_U8, .offset = offsetof(books_answered, mark), .count = 1, .bounded = true, .low = 0, .high = BOOKS_MARK_WITHDRAW},
    {.name = "mark_subject", .scalar = EV_U8, .offset = offsetof(books_answered, mark_subject), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_ACCOUNTS_MAX},
    {.name = "report", .scalar = EV_U8, .offset = offsetof(books_answered, report), .count = 1, .bounded = true, .low = 0, .high = BOOKS_REPORT_VAT},
    {.name = "supplier_class", .scalar = EV_U8, .offset = offsetof(books_answered, supplier_class), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_CLASS_MAX},
    {.name = "view", .scalar = EV_U8, .offset = offsetof(books_answered, view), .count = 1, .bounded = true, .low = 0, .high = BOOKS_VIEW_BOTH},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(books_answered, part), .count = 1, .bounded = true, .low = 0, .high = BOOKS_PART_CASH},
    {.name = "device", .scalar = EV_U8, .offset = offsetof(books_answered, device), .count = 1, .bounded = true, .low = 0, .high = BOOKS_DEVICES_MAX},
    {.name = "report_source", .scalar = EV_U8, .offset = offsetof(books_answered, report_source), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_REPORT_ZSUM},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_answered, reserved), .count = 1},
};

static const ev_field books_line_result_fields[] = {
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(books_line_result, amount_cents), .count = 1},
    {.name = "booked_day", .scalar = EV_I32, .offset = offsetof(books_line_result, booked_day), .count = 1},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(books_line_result, line), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(books_line_result, outcome), .count = 1,
     .bounded = true, .low = BOOKS_LINE_RECORDED, .high = BOOKS_LINE_REFUSED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(books_line_result, reason), .count = 1},
    {.name = "stopped_field", .scalar = EV_U8, .offset = offsetof(books_line_result, stopped_field), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_TEXT_PARTY_ACCOUNT},
    {.name = "stopped_reason", .scalar = EV_U8, .offset = offsetof(books_line_result, stopped_reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_line_result, reserved), .count = 4},
};

static const ev_field books_answered_batch_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(books_answered_batch, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(books_answered_batch, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(books_answered_batch, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(books_answered_batch, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_answered_batch, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(books_answered_batch, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(books_answered_batch, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(books_answered_batch, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(books_answered_batch, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "statement", .scalar = EV_U16, .offset = offsetof(books_answered_batch, statement), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_STATEMENTS_MAX},
    {.name = "account", .scalar = EV_U8, .offset = offsetof(books_answered_batch, account), .count = 1,
     .bounded = true, .low = 0, .high = BOOKS_ACCOUNTS_MAX},
    {.name = "line_count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(books_answered_batch, line_count), .count = 1,
     .bounded = true, .low = 1, .high = BOOKS_SUBMIT_LINES_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(books_answered_batch, outcome), .count = 1,
     .bounded = true, .low = BOOKS_OUTCOME_READ, .high = BOOKS_OUTCOME_BROKEN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_answered_batch, reserved), .count = 3},
};

static const ev_field books_raise_refused_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(books_raise_refused, subject), .count = BOOKS_SUBJECT_BYTES},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(books_raise_refused, kind), .count = 1,
     .bounded = true, .low = BOOKS_NOTIFY_STATEMENT_MISSING, .high = BOOKS_NOTIFY_CLOSED_CHANGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(books_raise_refused, reserved), .count = 6},
};

const ev_entry books_answered_lines_entry = {
    .name = "books.answered_lines", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered),
    .fields = books_answered_fields,
    .field_count = sizeof books_answered_fields / sizeof books_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_ANSWERED_TEXT_MAX};

const ev_entry books_answered_batch_entry = {
    .name = "books.answered_batch", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered_batch),
    .fields = books_answered_batch_fields,
    .field_count = sizeof books_answered_batch_fields / sizeof books_answered_batch_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = BOOKS_SUBMIT_LINES_MAX * sizeof(books_line_result),
    .tail_record_bytes = sizeof(books_line_result), .tail_fields = books_line_result_fields,
    .tail_field_count = sizeof books_line_result_fields / sizeof books_line_result_fields[0]};

const ev_entry books_answered_match_entry = {
    .name = "books.answered_match", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered),
    .fields = books_answered_fields,
    .field_count = sizeof books_answered_fields / sizeof books_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_ANSWERED_TEXT_MAX};

const ev_entry books_answered_status_entry = {
    .name = "books.answered_status", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered),
    .fields = books_answered_fields,
    .field_count = sizeof books_answered_fields / sizeof books_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_ANSWERED_TEXT_MAX};

const ev_entry books_answered_pnl_entry = {
    .name = "books.answered_pnl", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered),
    .fields = books_answered_fields,
    .field_count = sizeof books_answered_fields / sizeof books_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_ANSWERED_TEXT_MAX};

const ev_entry books_answered_devices_entry = {
    .name = "books.answered_devices", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered),
    .fields = books_answered_fields,
    .field_count = sizeof books_answered_fields / sizeof books_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_ANSWERED_TEXT_MAX};

const ev_entry books_answered_export_entry = {
    .name = "books.answered_export", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_answered),
    .fields = books_answered_fields,
    .field_count = sizeof books_answered_fields / sizeof books_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = BOOKS_ANSWERED_TEXT_MAX};

const ev_entry books_raise_refused_entry = {
    .name = "books.raise_refused", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(books_raise_refused),
    .fields = books_raise_refused_fields,
    .field_count = sizeof books_raise_refused_fields / sizeof books_raise_refused_fields[0]};
