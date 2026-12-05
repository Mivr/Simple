#include "systems/venue/people/catalog/people_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_field people_add_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(people_add, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(people_add, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(people_add, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(people_add, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_add, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(people_add, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(people_add, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(people_add, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(people_add, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_add, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_add, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_EMAIL_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(people_add, reserved), .count = 1},
};

static const ev_field people_update_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(people_update, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(people_update, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(people_update, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(people_update, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_update, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(people_update, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(people_update, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(people_update, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(people_update, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_update, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_update, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_update, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_EMAIL_MAX},
    {.name = "name_given", .scalar = EV_U8, .offset = offsetof(people_update, name_given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "email_given", .scalar = EV_U8, .offset = offsetof(people_update, email_given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_update, reserved), .count = PEOPLE_UPDATE_RESERVED_BYTES},
};

static const ev_field people_remove_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(people_remove, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(people_remove, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(people_remove, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(people_remove, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_remove, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(people_remove, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(people_remove, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(people_remove, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(people_remove, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_remove, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(people_remove, reserved), .count = 1},
};

static const ev_field people_added_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_added, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_added, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_NAME_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_added, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_EMAIL_MAX},
};

static const ev_field people_named_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_named, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_named, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PEOPLE_NAME_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(people_named, reserved), .count = 1},
};

static const ev_field people_email_set_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_email_set, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_email_set, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_EMAIL_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(people_email_set, reserved), .count = 1},
};

static const ev_field people_removed_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_removed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(people_removed, reserved), .count = 1},
};

static const ev_field people_rejected_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_rejected, person), .count = 1},
    {.name = "holder", .scalar = EV_U32, .offset = offsetof(people_rejected, holder), .count = 1},
    {.name = "request", .scalar = EV_U8, .offset = offsetof(people_rejected, request), .count = 1,
     .bounded = true, .low = PEOPLE_REQUEST_ADD, .high = PEOPLE_REQUEST_CALLER},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(people_rejected, reason), .count = 1,
     .bounded = true, .low = PEOPLE_REJECT_FULL, .high = PEOPLE_REJECT_REMOVED},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(people_rejected, reserved), .count = 1},
};

static const ev_field people_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(people_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(people_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(people_answered, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(people_answered, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(people_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(people_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(people_answered, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(people_answered, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_answered, person), .count = 1},
    {.name = "holder", .scalar = EV_U32, .offset = offsetof(people_answered, holder), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(people_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(people_answered, outcome), .count = 1,
     .bounded = true, .low = PEOPLE_OUTCOME_READ, .high = PEOPLE_OUTCOME_BAD_ARGUMENTS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(people_answered, reason), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_REJECT_REMOVED},
    {.name = "include_removed", .scalar = EV_U8, .offset = offsetof(people_answered, include_removed), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "name_given", .scalar = EV_U8, .offset = offsetof(people_answered, name_given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "email_given", .scalar = EV_U8, .offset = offsetof(people_answered, email_given), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_answered, reserved), .count = 1},
};

static const ev_field people_seed_next_fields[] = {
    {.name = "next", .scalar = EV_U32, .offset = offsetof(people_seed_next, next), .count = 1,
     .bounded = true, .low = 0, .high = PEOPLE_CAP},
    {.name = "done", .scalar = EV_U8, .offset = offsetof(people_seed_next, done), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(people_seed_next, reserved), .count = PEOPLE_SEED_NEXT_RESERVED_BYTES},
};

static const ev_field people_imported_call_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(people_imported_call, person), .count = 1},
    {.name = "toolset", .scalar = EV_U16, .offset = offsetof(people_imported_call, toolset), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(people_imported_call, tool), .count = 1},
};

const ev_entry people_add_entry = {
    .name = "people.add", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_add),
    .fields = people_add_fields, .field_count = sizeof people_add_fields / sizeof people_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_TEXT_MAX};

const ev_entry people_update_entry = {
    .name = "people.update", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_update),
    .fields = people_update_fields, .field_count = sizeof people_update_fields / sizeof people_update_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_TEXT_MAX};

const ev_entry people_remove_entry = {
    .name = "people.remove", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_remove),
    .fields = people_remove_fields, .field_count = sizeof people_remove_fields / sizeof people_remove_fields[0]};

const ev_entry people_added_entry = {
    .name = "people.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_added),
    .fields = people_added_fields, .field_count = sizeof people_added_fields / sizeof people_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_TEXT_MAX};

const ev_entry people_named_entry = {
    .name = "people.named", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_named),
    .fields = people_named_fields, .field_count = sizeof people_named_fields / sizeof people_named_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_NAME_MAX};

const ev_entry people_email_set_entry = {
    .name = "people.email_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_email_set),
    .fields = people_email_set_fields, .field_count = sizeof people_email_set_fields / sizeof people_email_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_EMAIL_MAX};

const ev_entry people_removed_entry = {
    .name = "people.removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_removed),
    .fields = people_removed_fields, .field_count = sizeof people_removed_fields / sizeof people_removed_fields[0]};

const ev_entry people_rejected_entry = {
    .name = "people.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_rejected),
    .fields = people_rejected_fields, .field_count = sizeof people_rejected_fields / sizeof people_rejected_fields[0]};

const ev_entry people_answered_entry = {
    .name = "people.answered", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_answered),
    .fields = people_answered_fields, .field_count = sizeof people_answered_fields / sizeof people_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PEOPLE_ANSWERED_TEXT_MAX};

const ev_entry people_seed_next_entry = {
    .name = "people.seed_next", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(people_seed_next),
    .fields = people_seed_next_fields, .field_count = sizeof people_seed_next_fields / sizeof people_seed_next_fields[0]};

const ev_entry people_imported_call_entry = {
    .name = "people.imported_call", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(people_imported_call),
    .fields = people_imported_call_fields, .field_count = sizeof people_imported_call_fields / sizeof people_imported_call_fields[0]};

static const ev_entry *const people_entries[] = {
    &people_add_entry, &people_update_entry, &people_remove_entry, &people_added_entry,
    &people_named_entry, &people_email_set_entry, &people_removed_entry, &people_rejected_entry,
    &people_answered_entry, &people_seed_next_entry, &people_imported_call_entry, &clock_tick_entry,
    &call_asked_entry, &call_reply_entry, &declare_row_entry, &caller_ask_entry,
    &caller_known_entry, &caller_gone_entry, &caller_refused_entry, &clock_wake_entry};

static const ev_catalog *const people_libraries[] = {&clock_library, &call_library, &declare_library, &caller_library};

const ev_catalog people_catalog = {
    .name = "venue.people",
    .scope = PEOPLE_SCOPE,
    .entries = people_entries,
    .entry_count = sizeof people_entries / sizeof people_entries[0],
    .libraries = people_libraries,
    .library_count = sizeof people_libraries / sizeof people_libraries[0],
};
