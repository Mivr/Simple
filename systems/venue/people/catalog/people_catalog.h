#ifndef SYSTEMS_VENUE_PEOPLE_CATALOG_PEOPLE_CATALOG_H
#define SYSTEMS_VENUE_PEOPLE_CATALOG_PEOPLE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    PEOPLE_SCOPE = 2,
    PEOPLE_ADD = PEOPLE_SCOPE * EV_SCOPE_KINDS + 0,
    PEOPLE_UPDATE = PEOPLE_SCOPE * EV_SCOPE_KINDS + 1,
    PEOPLE_REMOVE = PEOPLE_SCOPE * EV_SCOPE_KINDS + 2,
    PEOPLE_ADDED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 3,
    PEOPLE_NAMED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 4,
    PEOPLE_EMAIL_SET = PEOPLE_SCOPE * EV_SCOPE_KINDS + 5,
    PEOPLE_REMOVED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 6,
    PEOPLE_REJECTED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 7,
    PEOPLE_ANSWERED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 8,
    PEOPLE_SEED_NEXT = PEOPLE_SCOPE * EV_SCOPE_KINDS + 9,
    PEOPLE_IMPORTED_CALL = PEOPLE_SCOPE * EV_SCOPE_KINDS + 10,
    PEOPLE_CLOCK_TICK = PEOPLE_SCOPE * EV_SCOPE_KINDS + 11,
    PEOPLE_CALL_ASKED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 12,
    PEOPLE_CALL_REPLY = PEOPLE_SCOPE * EV_SCOPE_KINDS + 13,
    PEOPLE_DECLARE_ROW = PEOPLE_SCOPE * EV_SCOPE_KINDS + 14,
    PEOPLE_CALLER_ASK = PEOPLE_SCOPE * EV_SCOPE_KINDS + 15,
    PEOPLE_CALLER_KNOWN = PEOPLE_SCOPE * EV_SCOPE_KINDS + 16,
    PEOPLE_CALLER_GONE = PEOPLE_SCOPE * EV_SCOPE_KINDS + 17,
    PEOPLE_CALLER_REFUSED = PEOPLE_SCOPE * EV_SCOPE_KINDS + 18,
    PEOPLE_CLOCK_WAKE = PEOPLE_SCOPE * EV_SCOPE_KINDS + 19
};

enum { PEOPLE_ENTRY_COUNT = 20, PEOPLE_LIBRARY_COUNT = 4, PEOPLE_TOOLS = 4 };

enum { PEOPLE_TOOL_LIST = 0, PEOPLE_TOOL_ADD = 1, PEOPLE_TOOL_UPDATE = 2, PEOPLE_TOOL_REMOVE = 3, PEOPLE_TOOL_COUNT = 4 };

enum {
    PEOPLE_CAP = 128,
    PEOPLE_NAME_MAX = 64,
    PEOPLE_EMAIL_MAX = 64,
    PEOPLE_TEXT_MAX = 128,
    PEOPLE_ANSWERED_TEXT_MAX = 4096,
    PEOPLE_ADD_BYTES = 40,
    PEOPLE_UPDATE_BYTES = 48,
    PEOPLE_REMOVE_BYTES = 40,
    PEOPLE_ADDED_BYTES = 8,
    PEOPLE_NAMED_BYTES = 8,
    PEOPLE_EMAIL_SET_BYTES = 8,
    PEOPLE_REMOVED_BYTES = 8,
    PEOPLE_REJECTED_BYTES = 12,
    PEOPLE_ANSWERED_BYTES = 48,
    PEOPLE_SEED_NEXT_BYTES = 8,
    PEOPLE_IMPORTED_CALL_BYTES = 8
};

enum { PEOPLE_UPDATE_RESERVED_BYTES = 6, PEOPLE_SEED_NEXT_RESERVED_BYTES = 3 };

enum {
    PEOPLE_REQUEST_ADD = 1,
    PEOPLE_REQUEST_UPDATE = 2,
    PEOPLE_REQUEST_REMOVE = 3,
    PEOPLE_REQUEST_CALLER = 4
};

enum {
    PEOPLE_REJECT_FULL = 1,
    PEOPLE_REJECT_BAD_COMMAND = 2,
    PEOPLE_REJECT_BAD_NAME = 3,
    PEOPLE_REJECT_BAD_EMAIL = 4,
    PEOPLE_REJECT_EMAIL_TAKEN = 5,
    PEOPLE_REJECT_NO_PERSON = 6,
    PEOPLE_REJECT_REMOVED = 7
};

enum {
    PEOPLE_OUTCOME_READ = 1,
    PEOPLE_OUTCOME_CHANGED = 2,
    PEOPLE_OUTCOME_UNCHANGED = 3,
    PEOPLE_OUTCOME_REFUSED = 4,
    PEOPLE_OUTCOME_BAD_ARGUMENTS = 5
};

typedef struct people_add {
    call_request call;
    uint16_t name_bytes;
    uint16_t email_bytes;
    uint32_t reserved;
} people_add;

typedef struct people_update {
    call_request call;
    uint32_t person;
    uint16_t name_bytes;
    uint16_t email_bytes;
    uint8_t name_given;
    uint8_t email_given;
    uint8_t reserved[PEOPLE_UPDATE_RESERVED_BYTES];
} people_update;

typedef struct people_remove {
    call_request call;
    uint32_t person;
    uint32_t reserved;
} people_remove;

typedef struct people_added {
    uint32_t person;
    uint16_t name_bytes;
    uint16_t email_bytes;
} people_added;

typedef struct people_named {
    uint32_t person;
    uint16_t name_bytes;
    uint16_t reserved;
} people_named;

typedef struct people_email_set {
    uint32_t person;
    uint16_t email_bytes;
    uint16_t reserved;
} people_email_set;

typedef struct people_removed {
    uint32_t person;
    uint32_t reserved;
} people_removed;

typedef struct people_rejected {
    uint32_t person;
    uint32_t holder;
    uint8_t request;
    uint8_t reason;
    uint16_t reserved;
} people_rejected;

typedef struct people_answered {
    call_request call;
    uint32_t person;
    uint32_t holder;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t include_removed;
    uint8_t name_given;
    uint8_t email_given;
    uint8_t reserved;
} people_answered;

typedef struct people_seed_next {
    uint32_t next;
    uint8_t done;
    uint8_t reserved[PEOPLE_SEED_NEXT_RESERVED_BYTES];
} people_seed_next;

typedef struct people_imported_call {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
} people_imported_call;

_Static_assert(sizeof(people_add) == PEOPLE_ADD_BYTES, "people.add is 40 bytes");
_Static_assert(offsetof(people_add, name_bytes) == 32, "people_add.name_bytes is at 32");
_Static_assert(offsetof(people_add, email_bytes) == 34, "people_add.email_bytes is at 34");
_Static_assert(offsetof(people_add, reserved) == 36, "people_add.reserved is at 36");
_Static_assert(sizeof(people_update) == PEOPLE_UPDATE_BYTES, "people.update is 48 bytes");
_Static_assert(offsetof(people_update, person) == 32, "people_update.person is at 32");
_Static_assert(offsetof(people_update, name_bytes) == 36, "people_update.name_bytes is at 36");
_Static_assert(offsetof(people_update, email_bytes) == 38, "people_update.email_bytes is at 38");
_Static_assert(offsetof(people_update, name_given) == 40, "people_update.name_given is at 40");
_Static_assert(offsetof(people_update, email_given) == 41, "people_update.email_given is at 41");
_Static_assert(offsetof(people_update, reserved) == 42, "people_update.reserved is at 42");
_Static_assert(sizeof(people_remove) == PEOPLE_REMOVE_BYTES, "people.remove is 40 bytes");
_Static_assert(offsetof(people_remove, person) == 32, "people_remove.person is at 32");
_Static_assert(offsetof(people_remove, reserved) == 36, "people_remove.reserved is at 36");
_Static_assert(sizeof(people_added) == PEOPLE_ADDED_BYTES, "people.added is 8 bytes");
_Static_assert(offsetof(people_added, name_bytes) == 4, "people_added.name_bytes is at 4");
_Static_assert(offsetof(people_added, email_bytes) == 6, "people_added.email_bytes is at 6");
_Static_assert(sizeof(people_named) == PEOPLE_NAMED_BYTES, "people.named is 8 bytes");
_Static_assert(offsetof(people_named, name_bytes) == 4, "people_named.name_bytes is at 4");
_Static_assert(offsetof(people_named, reserved) == 6, "people_named.reserved is at 6");
_Static_assert(sizeof(people_email_set) == PEOPLE_EMAIL_SET_BYTES, "people.email_set is 8 bytes");
_Static_assert(offsetof(people_email_set, email_bytes) == 4, "people_email_set.email_bytes is at 4");
_Static_assert(offsetof(people_email_set, reserved) == 6, "people_email_set.reserved is at 6");
_Static_assert(sizeof(people_removed) == PEOPLE_REMOVED_BYTES, "people.removed is 8 bytes");
_Static_assert(offsetof(people_removed, reserved) == 4, "people_removed.reserved is at 4");
_Static_assert(sizeof(people_rejected) == PEOPLE_REJECTED_BYTES, "people.rejected is 12 bytes");
_Static_assert(offsetof(people_rejected, holder) == 4, "people_rejected.holder is at 4");
_Static_assert(offsetof(people_rejected, request) == 8, "people_rejected.request is at 8");
_Static_assert(offsetof(people_rejected, reason) == 9, "people_rejected.reason is at 9");
_Static_assert(offsetof(people_rejected, reserved) == 10, "people_rejected.reserved is at 10");
_Static_assert(sizeof(people_answered) == PEOPLE_ANSWERED_BYTES, "people.answered is 48 bytes");
_Static_assert(offsetof(people_answered, person) == 32, "people_answered.person is at 32");
_Static_assert(offsetof(people_answered, holder) == 36, "people_answered.holder is at 36");
_Static_assert(offsetof(people_answered, text_bytes) == 40, "people_answered.text_bytes is at 40");
_Static_assert(offsetof(people_answered, outcome) == 42, "people_answered.outcome is at 42");
_Static_assert(offsetof(people_answered, reason) == 43, "people_answered.reason is at 43");
_Static_assert(offsetof(people_answered, include_removed) == 44, "people_answered.include_removed is at 44");
_Static_assert(offsetof(people_answered, name_given) == 45, "people_answered.name_given is at 45");
_Static_assert(offsetof(people_answered, email_given) == 46, "people_answered.email_given is at 46");
_Static_assert(offsetof(people_answered, reserved) == 47, "people_answered.reserved is at 47");
_Static_assert(sizeof(people_seed_next) == PEOPLE_SEED_NEXT_BYTES, "people.seed_next is 8 bytes");
_Static_assert(offsetof(people_seed_next, done) == 4, "people_seed_next.done is at 4");
_Static_assert(offsetof(people_seed_next, reserved) == 5, "people_seed_next.reserved is at 5");
_Static_assert(sizeof(people_imported_call) == PEOPLE_IMPORTED_CALL_BYTES, "people.imported_call is 8 bytes");
_Static_assert(offsetof(people_imported_call, toolset) == 4, "people_imported_call.toolset is at 4");
_Static_assert(offsetof(people_imported_call, tool) == 6, "people_imported_call.tool is at 6");

extern const ev_entry people_add_entry;
extern const ev_entry people_update_entry;
extern const ev_entry people_remove_entry;
extern const ev_entry people_added_entry;
extern const ev_entry people_named_entry;
extern const ev_entry people_email_set_entry;
extern const ev_entry people_removed_entry;
extern const ev_entry people_rejected_entry;
extern const ev_entry people_answered_entry;
extern const ev_entry people_seed_next_entry;
extern const ev_entry people_imported_call_entry;
extern const ev_catalog people_catalog;
extern const declare_tool people_rows[];
extern const declare_table people_table;

#endif
