#include "systems/venue/feedback/catalog/feedback_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_field feedback_open_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(feedback_open, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(feedback_open, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(feedback_open, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(feedback_open, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_open, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(feedback_open, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(feedback_open, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(feedback_open, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(feedback_open, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_open, title_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_TITLE_MAX},
    {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_open, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_BODY_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(feedback_open, kind), .count = 1,
     .bounded = true, .low = FEEDBACK_KIND_FEATURE, .high = FEEDBACK_KIND_BUG},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_open, reserved), .count = FEEDBACK_OPEN_RESERVED_BYTES},
};

static const ev_field feedback_edit_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(feedback_edit, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(feedback_edit, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(feedback_edit, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(feedback_edit, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_edit, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(feedback_edit, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(feedback_edit, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(feedback_edit, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(feedback_edit, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_edit, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_edit, title_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_TITLE_MAX},
    {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_edit, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_BODY_MAX},
    {.name = "edits", .scalar = EV_U8, .offset = offsetof(feedback_edit, edits), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_EDITS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_edit, reserved), .count = FEEDBACK_EDIT_RESERVED_BYTES},
};

static const ev_field feedback_set_status_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(feedback_set_status, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(feedback_set_status, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(feedback_set_status, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(feedback_set_status, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_set_status, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(feedback_set_status, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(feedback_set_status, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(feedback_set_status, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(feedback_set_status, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_set_status, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "duplicate_of", .scalar = EV_U32, .offset = offsetof(feedback_set_status, duplicate_of), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_set_status, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_NOTE_MAX},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(feedback_set_status, status), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_STATUS_WITHDRAWN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_set_status, reserved), .count = FEEDBACK_SET_STATUS_RESERVED_BYTES},
};

static const ev_field feedback_comment_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(feedback_comment, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(feedback_comment, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(feedback_comment, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(feedback_comment, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_comment, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(feedback_comment, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(feedback_comment, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(feedback_comment, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(feedback_comment, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_comment, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_comment, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_COMMENT_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(feedback_comment, reserved), .count = 1},
};

static const ev_field feedback_opened_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_opened, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "author", .scalar = EV_U32, .offset = offsetof(feedback_opened, author), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_opened, title_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_TITLE_MAX},
    {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_opened, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_BODY_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(feedback_opened, kind), .count = 1,
     .bounded = true, .low = FEEDBACK_KIND_FEATURE, .high = FEEDBACK_KIND_BUG},
    {.name = "missing", .scalar = EV_U8, .offset = offsetof(feedback_opened, missing), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_MISSING_ALL},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(feedback_opened, reserved), .count = 1},
};

static const ev_field feedback_edited_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_edited, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(feedback_edited, editor), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_edited, title_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_TITLE_MAX},
    {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_edited, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_BODY_MAX},
    {.name = "edits", .scalar = EV_U8, .offset = offsetof(feedback_edited, edits), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_EDITS_ALL},
    {.name = "missing", .scalar = EV_U8, .offset = offsetof(feedback_edited, missing), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_MISSING_ALL},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(feedback_edited, reserved), .count = 1},
};

static const ev_field feedback_status_set_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_status_set, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "changer", .scalar = EV_U32, .offset = offsetof(feedback_status_set, changer), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "duplicate_of", .scalar = EV_U32, .offset = offsetof(feedback_status_set, duplicate_of), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_status_set, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_NOTE_MAX},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(feedback_status_set, status), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_STATUS_WITHDRAWN},
    {.name = "from_status", .scalar = EV_U8, .offset = offsetof(feedback_status_set, from_status), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_STATUS_WITHDRAWN},
};

static const ev_field feedback_commented_fields[] = {
    {.name = "comment", .scalar = EV_U32, .offset = offsetof(feedback_commented, comment), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_commented, request), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "author", .scalar = EV_U32, .offset = offsetof(feedback_commented, author), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_commented, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_COMMENT_MAX},
    {.name = "missing", .scalar = EV_U8, .offset = offsetof(feedback_commented, missing), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_commented, reserved), .count = 1},
};

static const ev_field feedback_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U32, .offset = offsetof(feedback_rejected, subject), .count = 1},
    {.name = "command", .scalar = EV_U8, .offset = offsetof(feedback_rejected, command), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_COMMAND_COMMENT},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(feedback_rejected, reason), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_REJECT_BAD_DUPLICATE},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(feedback_rejected, field), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_FIELD_COMMENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_rejected, reserved), .count = 1},
};

static const ev_field feedback_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(feedback_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(feedback_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(feedback_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(feedback_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(feedback_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(feedback_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(feedback_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(feedback_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "request", .scalar = EV_U32, .offset = offsetof(feedback_answered, request), .count = 1},
    {.name = "position", .scalar = EV_U32, .offset = offsetof(feedback_answered, position), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_COMMENTS_CAP},
    {.name = "duplicate_of", .scalar = EV_U32, .offset = offsetof(feedback_answered, duplicate_of), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(feedback_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(feedback_answered, outcome), .count = 1,
     .bounded = true, .low = 1, .high = FEEDBACK_OUTCOME_BAD_ARGUMENTS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(feedback_answered, reason), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_REJECT_BAD_DUPLICATE},
    {.name = "word", .scalar = EV_U8, .offset = offsetof(feedback_answered, word), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_WORD_WITHDRAWN},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(feedback_answered, kind), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_KIND_BUG},
    {.name = "mine", .scalar = EV_U8, .offset = offsetof(feedback_answered, mine), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "missing", .scalar = EV_U8, .offset = offsetof(feedback_answered, missing), .count = 1,
     .bounded = true, .low = 0, .high = FEEDBACK_MISSING_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(feedback_answered, reserved), .count = FEEDBACK_ANSWERED_RESERVED_BYTES},
};

const ev_entry feedback_open_entry = {
    .name = "feedback.open", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_open),
    .fields = feedback_open_fields, .field_count = sizeof feedback_open_fields / sizeof feedback_open_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_TITLE_BODY_MAX};

const ev_entry feedback_edit_entry = {
    .name = "feedback.edit", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_edit),
    .fields = feedback_edit_fields, .field_count = sizeof feedback_edit_fields / sizeof feedback_edit_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_TITLE_BODY_MAX};

const ev_entry feedback_set_status_entry = {
    .name = "feedback.set_status", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_set_status),
    .fields = feedback_set_status_fields, .field_count = sizeof feedback_set_status_fields / sizeof feedback_set_status_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_NOTE_MAX};

const ev_entry feedback_comment_entry = {
    .name = "feedback.comment", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_comment),
    .fields = feedback_comment_fields, .field_count = sizeof feedback_comment_fields / sizeof feedback_comment_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_COMMENT_MAX};

const ev_entry feedback_opened_entry = {
    .name = "feedback.opened", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_opened),
    .fields = feedback_opened_fields, .field_count = sizeof feedback_opened_fields / sizeof feedback_opened_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_TITLE_BODY_MAX};

const ev_entry feedback_edited_entry = {
    .name = "feedback.edited", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_edited),
    .fields = feedback_edited_fields, .field_count = sizeof feedback_edited_fields / sizeof feedback_edited_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_TITLE_BODY_MAX};

const ev_entry feedback_status_set_entry = {
    .name = "feedback.status_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_status_set),
    .fields = feedback_status_set_fields, .field_count = sizeof feedback_status_set_fields / sizeof feedback_status_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_NOTE_MAX};

const ev_entry feedback_commented_entry = {
    .name = "feedback.commented", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_commented),
    .fields = feedback_commented_fields, .field_count = sizeof feedback_commented_fields / sizeof feedback_commented_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_COMMENT_MAX};

const ev_entry feedback_rejected_entry = {
    .name = "feedback.rejected", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_rejected),
    .fields = feedback_rejected_fields, .field_count = sizeof feedback_rejected_fields / sizeof feedback_rejected_fields[0]};

const ev_entry feedback_answered_entry = {
    .name = "feedback.answered", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(feedback_answered),
    .fields = feedback_answered_fields, .field_count = sizeof feedback_answered_fields / sizeof feedback_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FEEDBACK_ANSWERED_TEXT_MAX};

static const ev_entry *const feedback_entries[] = {
    &feedback_open_entry, &feedback_edit_entry, &feedback_set_status_entry, &feedback_comment_entry,
    &feedback_opened_entry, &feedback_edited_entry, &feedback_status_set_entry, &feedback_commented_entry,
    &feedback_rejected_entry, &feedback_answered_entry, &clock_tick_entry, &call_asked_entry,
    &call_reply_entry, &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const feedback_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog feedback_catalog = {
    .name = "venue.feedback",
    .scope = FEEDBACK_SCOPE,
    .entries = feedback_entries,
    .entry_count = sizeof feedback_entries / sizeof feedback_entries[0],
    .libraries = feedback_libraries,
    .library_count = sizeof feedback_libraries / sizeof feedback_libraries[0],
};
