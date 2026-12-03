#include "systems/front/notify/catalog/notify_catalog.h"

static const ev_field notify_raise_fields[] = {
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notify_raise, kind), .count = 1,
     .bounded = true, .low = NOTIFY_KIND_FIRST, .high = NOTIFY_KIND_LAST},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notify_raise, title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = NOTIFY_TITLE_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(notify_raise, night), .count = 1,
     .bounded = true, .low = 0, .high = INT32_MAX},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(notify_raise, amount_cents), .count = 1},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notify_raise, subject), .count = NOTIFY_SUBJECT_BYTES},
};

static const ev_field notify_opened_fields[] = {
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notify_opened, kind), .count = 1,
     .bounded = true, .low = NOTIFY_KIND_FIRST, .high = NOTIFY_KIND_LAST},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notify_opened, title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = NOTIFY_TITLE_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(notify_opened, night), .count = 1,
     .bounded = true, .low = 0, .high = INT32_MAX},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(notify_opened, amount_cents), .count = 1},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notify_opened, subject), .count = NOTIFY_SUBJECT_BYTES},
};

static const ev_field notify_rejected_fields[] = {
    {.name = "notification", .scalar = EV_U32, .offset = offsetof(notify_rejected, notification), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notify_rejected, kind), .count = 1,
     .bounded = true, .low = NOTIFY_KIND_FIRST, .high = NOTIFY_KIND_LAST},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(notify_rejected, reason), .count = 1,
     .bounded = true, .low = NOTIFY_REJECT_BAD_FIELD, .high = NOTIFY_REJECT_LIST_FULL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(notify_rejected, reserved), .count = 1},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notify_rejected, subject), .count = NOTIFY_SUBJECT_BYTES},
};

static const ev_field notify_refused_fields[] = {
    {.name = "notification", .scalar = EV_U32, .offset = offsetof(notify_refused, notification), .count = 1},
    {.name = "request", .scalar = EV_U8, .offset = offsetof(notify_refused, request), .count = 1,
     .bounded = true, .low = NOTIFY_REQUEST_MARK_DONE, .high = NOTIFY_REQUEST_PUT_NOTE},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(notify_refused, reason), .count = 1,
     .bounded = true, .low = NOTIFY_REJECT_BAD_FIELD, .high = NOTIFY_REJECT_NOTE_DONE},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(notify_refused, reserved), .count = 1},
};

static const ev_field notify_done_fields[] = {
    {.name = "notification", .scalar = EV_U32, .offset = offsetof(notify_done, notification), .count = 1,
     .bounded = true, .low = 1, .high = NOTIFY_CAP},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notify_done, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notify_done, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_NOTE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(notify_done, reserved), .count = NOTIFY_DONE_RESERVED_BYTES},
};

static const ev_field notify_mark_done_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(notify_mark_done, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(notify_mark_done, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(notify_mark_done, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(notify_mark_done, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(notify_mark_done, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(notify_mark_done, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(notify_mark_done, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(notify_mark_done, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(notify_mark_done, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "notification", .scalar = EV_U32, .offset = offsetof(notify_mark_done, notification), .count = 1,
     .bounded = true, .low = 1, .high = NOTIFY_CAP},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notify_mark_done, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_NOTE_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(notify_mark_done, reserved), .count = 1},
};

static const ev_field notify_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(notify_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(notify_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(notify_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(notify_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(notify_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(notify_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(notify_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(notify_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(notify_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "notification", .scalar = EV_U32, .offset = offsetof(notify_answered, notification), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_CAP},
    {.name = "from_day", .scalar = EV_I32, .offset = offsetof(notify_answered, from_day), .count = 1,
     .bounded = true, .low = 0, .high = INT32_MAX},
    {.name = "to_day", .scalar = EV_I32, .offset = offsetof(notify_answered, to_day), .count = 1,
     .bounded = true, .low = 0, .high = INT32_MAX},
    {.name = "offset", .scalar = EV_U16, .offset = offsetof(notify_answered, offset), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_CAP},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notify_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(notify_answered, outcome), .count = 1,
     .bounded = true, .low = NOTIFY_OUTCOME_READ, .high = NOTIFY_OUTCOME_BAD_ARGUMENTS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(notify_answered, reason), .count = 1,
     .bounded = true, .low = 0, .high = NOTIFY_REJECT_LIST_FULL},
    {.name = "show", .scalar = EV_U8, .offset = offsetof(notify_answered, show), .count = 1,
     .bounded = true, .low = NOTIFY_SHOW_NONE, .high = NOTIFY_SHOW_ALL},
    {.name = "note_given", .scalar = EV_U8, .offset = offsetof(notify_answered, note_given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(notify_answered, reserved), .count = 1},
};

static const ev_field notify_imported_call_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notify_imported_call, person), .count = 1},
    {.name = "toolset", .scalar = EV_U16, .offset = offsetof(notify_imported_call, toolset), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(notify_imported_call, tool), .count = 1},
};

const ev_entry notify_raise_entry = {
    .name = "notify.raise", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_raise),
    .fields = notify_raise_fields, .field_count = sizeof notify_raise_fields / sizeof notify_raise_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_TITLE_MAX};

const ev_entry notify_opened_entry = {
    .name = "notify.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_opened),
    .fields = notify_opened_fields, .field_count = sizeof notify_opened_fields / sizeof notify_opened_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_TITLE_MAX};

const ev_entry notify_rejected_entry = {
    .name = "notify.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_rejected),
    .fields = notify_rejected_fields, .field_count = sizeof notify_rejected_fields / sizeof notify_rejected_fields[0]};

const ev_entry notify_done_entry = {
    .name = "notify.done", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_done),
    .fields = notify_done_fields, .field_count = sizeof notify_done_fields / sizeof notify_done_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_NOTE_MAX};

const ev_entry notify_mark_done_entry = {
    .name = "notify.mark_done", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_mark_done),
    .fields = notify_mark_done_fields, .field_count = sizeof notify_mark_done_fields / sizeof notify_mark_done_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_NOTE_MAX};

const ev_entry notify_answered_entry = {
    .name = "notify.answered", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_answered),
    .fields = notify_answered_fields, .field_count = sizeof notify_answered_fields / sizeof notify_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTIFY_ANSWERED_TEXT_MAX};

const ev_entry notify_imported_call_entry = {
    .name = "notify.imported_call", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(notify_imported_call),
    .fields = notify_imported_call_fields, .field_count = sizeof notify_imported_call_fields / sizeof notify_imported_call_fields[0]};

const ev_entry notify_refused_entry = {
    .name = "notify.refused", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notify_refused),
    .fields = notify_refused_fields, .field_count = sizeof notify_refused_fields / sizeof notify_refused_fields[0]};

static const ev_entry *const notify_entries[] = {
    &notify_raise_entry, &notify_opened_entry, &notify_rejected_entry, &notify_refused_entry,
    &notify_done_entry, &notify_mark_done_entry, &notify_answered_entry, &notify_imported_call_entry};

const ev_catalog notify_catalog = {
    .name = "front.notify",
    .scope = NOTIFY_SCOPE,
    .entries = notify_entries,
    .entry_count = sizeof notify_entries / sizeof notify_entries[0],
    .libraries = NULL,
    .library_count = 0,
};
