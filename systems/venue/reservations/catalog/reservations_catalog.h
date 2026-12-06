#ifndef SYSTEMS_VENUE_RESERVATIONS_CATALOG_RESERVATIONS_CATALOG_H
#define SYSTEMS_VENUE_RESERVATIONS_CATALOG_RESERVATIONS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    RESERVATIONS_SCOPE = 3,
    RESERVATIONS_PUT = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 0,
    RESERVATIONS_PUT_CANCELLED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 1,
    RESERVATIONS_DROP = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 2,
    RESERVATIONS_APPLY = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 3,
    RESERVATIONS_FAIL = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 4,
    RESERVATIONS_SET = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 5,
    RESERVATIONS_CANCELLED_AT = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 6,
    RESERVATIONS_TEXT_SET = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 7,
    RESERVATIONS_REMOVED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 8,
    RESERVATIONS_CHANGED_OUTSIDE = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 9,
    RESERVATIONS_REQUESTED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 10,
    RESERVATIONS_APPLIED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 11,
    RESERVATIONS_FAILED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 12,
    RESERVATIONS_CHANGE_FORGOTTEN = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 13,
    RESERVATIONS_REJECTED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 14,
    RESERVATIONS_BOOK = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 15,
    RESERVATIONS_UPDATE = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 16,
    RESERVATIONS_CANCEL = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 17,
    RESERVATIONS_REINSTATE = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 18,
    RESERVATIONS_ANSWERED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 19,
    RESERVATIONS_CLOCK_TICK = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 20,
    RESERVATIONS_CALL_ASKED = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 21,
    RESERVATIONS_CALL_REPLY = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 22,
    RESERVATIONS_DECLARE_ROW = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 23,
    RESERVATIONS_CLOCK_WAKE = RESERVATIONS_SCOPE * EV_SCOPE_KINDS + 24
};

enum {
    RESERVATIONS_OWN_ENTRY_COUNT = 20,
    RESERVATIONS_LIBRARY_COUNT = 3,
    RESERVATIONS_ENTRY_COUNT = 25
};

enum {
    RESERVATIONS_ID_BYTES = 16,
    RESERVATIONS_TABLE_BYTES = 16,
    RESERVATIONS_LANG_BYTES = 2,
    RESERVATIONS_OUTCOME_REASON_BYTES = 48,
    RESERVATIONS_NAME_MAX = 128,
    RESERVATIONS_PHONE_MAX = 32,
    RESERVATIONS_EMAIL_MAX = 128,
    RESERVATIONS_NOTES_MAX = 1024,
    RESERVATIONS_REASON_MAX = 128,
    RESERVATIONS_TEXTS_TAIL_MAX = 1440,
    RESERVATIONS_BOOK_TAIL_MAX = 1312,
    RESERVATIONS_ANSWERED_TEXT_MAX = 4096
};

enum {
    RESERVATIONS_PARTY_MIN = 2,
    RESERVATIONS_PARTY_MAX = 6,
    RESERVATIONS_PARTY_MIRROR_MAX = 255,
    RESERVATIONS_ARRIVAL_LOCAL_MAX = 1439,
    RESERVATIONS_ARRIVAL_MIRROR_MAX = 1799,
    RESERVATIONS_ARRIVAL_ASK_MAX = 5999
};

enum { RESERVATIONS_STATUS_ACTIVE = 1, RESERVATIONS_STATUS_CANCELLED = 2 };

enum {
    RESERVATIONS_KIND_UPDATE = 1,
    RESERVATIONS_KIND_CANCEL = 2,
    RESERVATIONS_KIND_REINSTATE = 3,
    RESERVATIONS_KIND_BOOK = 4
};

enum {
    RESERVATIONS_FIELD_NONE = 0,
    RESERVATIONS_FIELD_NAME = 1,
    RESERVATIONS_FIELD_PHONE = 2,
    RESERVATIONS_FIELD_EMAIL = 3,
    RESERVATIONS_FIELD_NOTES = 4,
    RESERVATIONS_FIELD_REASON = 5
};

enum {
    RESERVATIONS_TEXT_BIT_NAME = 1,
    RESERVATIONS_TEXT_BIT_PHONE = 2,
    RESERVATIONS_TEXT_BIT_EMAIL = 4,
    RESERVATIONS_TEXT_BIT_NOTES = 8,
    RESERVATIONS_TEXT_BIT_REASON = 16,
    RESERVATIONS_TEXTS_ALL = 31
};

enum {
    RESERVATIONS_CHANGE_TABLE = 1,
    RESERVATIONS_CHANGE_PARTY = 2,
    RESERVATIONS_CHANGE_ARRIVAL = 4,
    RESERVATIONS_CHANGE_NOTES = 8,
    RESERVATIONS_CHANGE_STATUS = 16,
    RESERVATIONS_CHANGE_EVENT = 32,
    RESERVATIONS_CHANGE_GUEST = 64,
    RESERVATIONS_UPDATE_FIELDS_ALL = 15,
    RESERVATIONS_CHANGE_FIELDS_ALL = 127
};

enum {
    RESERVATIONS_COMMAND_NONE = 0,
    RESERVATIONS_COMMAND_PUT = 1,
    RESERVATIONS_COMMAND_PUT_CANCELLED = 2,
    RESERVATIONS_COMMAND_PUT_TEXT = 3,
    RESERVATIONS_COMMAND_DROP = 4,
    RESERVATIONS_COMMAND_REQUEST = 5,
    RESERVATIONS_COMMAND_REQUEST_TEXT = 6,
    RESERVATIONS_COMMAND_APPLY = 7,
    RESERVATIONS_COMMAND_FAIL = 8
};

enum {
    RESERVATIONS_REJECT_FULL = 1,
    RESERVATIONS_REJECT_CHANGES_FULL = 2,
    RESERVATIONS_REJECT_TEXTS_FULL = 3,
    RESERVATIONS_REJECT_BAD_FIELD = 4,
    RESERVATIONS_REJECT_BAD_PARTY = 5,
    RESERVATIONS_REJECT_BAD_ARRIVAL = 6,
    RESERVATIONS_REJECT_BAD_TABLE = 7,
    RESERVATIONS_REJECT_TABLE_TAKEN = 8,
    RESERVATIONS_REJECT_NO_EVENT = 9,
    RESERVATIONS_REJECT_EVENT_ENDED = 10,
    RESERVATIONS_REJECT_UNKNOWN = 11,
    RESERVATIONS_REJECT_NOT_ACTIVE = 12,
    RESERVATIONS_REJECT_NOT_CANCELLED = 13,
    RESERVATIONS_REJECT_BAD_TEXT = 14,
    RESERVATIONS_REJECT_TEXT_ORDER = 15,
    RESERVATIONS_REJECT_NOT_WAITING = 16,
    RESERVATIONS_REJECT_NOT_READY = 17
};

enum {
    RESERVATIONS_OUTCOME_READ = 1,
    RESERVATIONS_OUTCOME_REQUESTED = 2,
    RESERVATIONS_OUTCOME_REFUSED = 3,
    RESERVATIONS_OUTCOME_BAD_ARGUMENTS = 4
};

enum { RESERVATIONS_TARGET_NONE = 0, RESERVATIONS_TARGET_EVENT = 1, RESERVATIONS_TARGET_NIGHT = 2 };

enum {
    RESERVATIONS_TOOL_LIST = 0,
    RESERVATIONS_TOOL_GET = 1,
    RESERVATIONS_TOOL_UPDATE = 2,
    RESERVATIONS_TOOL_CANCEL = 3,
    RESERVATIONS_TOOL_REINSTATE = 4,
    RESERVATIONS_TOOL_BOOK = 5,
    RESERVATIONS_TOOL_COUNT = 6
};

enum {
    RESERVATIONS_CORE_BYTES = 88,
    RESERVATIONS_CANCELLED_BYTES = 24,
    RESERVATIONS_REMOVAL_BYTES = 16,
    RESERVATIONS_TEXT_SET_BYTES = 24,
    RESERVATIONS_OUTSIDE_BYTES = 32,
    RESERVATIONS_REQUESTED_BYTES = 80,
    RESERVATIONS_OUTCOME_BYTES = 72,
    RESERVATIONS_FORGOTTEN_BYTES = 8,
    RESERVATIONS_REJECTED_BYTES = 24,
    RESERVATIONS_BOOK_BYTES = 80,
    RESERVATIONS_UPDATE_BYTES = 72,
    RESERVATIONS_CANCEL_BYTES = 56,
    RESERVATIONS_REINSTATE_BYTES = 48,
    RESERVATIONS_ANSWERED_BYTES = 104
};

typedef struct reservations_core {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    uint8_t event[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    int64_t created_utc;
    int64_t updated_utc;
    uint16_t arrival_min;
    uint8_t party;
    uint8_t status;
    char lang[RESERVATIONS_LANG_BYTES];
    uint8_t texts;
    uint8_t reserved_core;
    uint16_t name_bytes;
    uint16_t phone_bytes;
    uint16_t email_bytes;
    uint16_t notes_bytes;
    uint16_t reason_bytes;
    uint8_t reserved[6];
} reservations_core;

typedef struct reservations_cancelled {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    int64_t cancelled_utc;
} reservations_cancelled;

typedef struct reservations_removal {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
} reservations_removal;

typedef struct reservations_text_set {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    uint8_t field;
    uint8_t reserved_field;
    uint16_t text_bytes;
    uint32_t reserved;
} reservations_text_set;

typedef struct reservations_outside {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    int64_t updated_utc;
    uint8_t fields;
    uint8_t reserved[7];
} reservations_outside;

typedef struct reservations_requested {
    uint8_t resv[RESERVATIONS_ID_BYTES];
    uint8_t event[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    uint32_t person;
    uint32_t change;
    uint16_t arrival_min;
    uint8_t kind;
    uint8_t fields;
    uint8_t party;
    uint8_t texts;
    char lang[RESERVATIONS_LANG_BYTES];
    uint16_t name_bytes;
    uint16_t phone_bytes;
    uint16_t email_bytes;
    uint16_t notes_bytes;
    uint16_t reason_bytes;
    uint8_t reserved[6];
} reservations_requested;

typedef struct reservations_outcome {
    uint32_t change;
    uint8_t kind;
    uint8_t fields;
    uint8_t texts;
    uint8_t applies;
    uint8_t resv[RESERVATIONS_ID_BYTES];
    char reason[RESERVATIONS_OUTCOME_REASON_BYTES];
} reservations_outcome;

typedef struct reservations_forgotten {
    uint32_t change;
    uint32_t reserved;
} reservations_forgotten;

typedef struct reservations_rejected {
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    uint32_t change;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
} reservations_rejected;

typedef struct reservations_book {
    call_request call;
    uint8_t event[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    uint16_t arrival_min;
    uint8_t party;
    uint8_t reserved_party;
    char lang[RESERVATIONS_LANG_BYTES];
    uint16_t name_bytes;
    uint16_t phone_bytes;
    uint16_t email_bytes;
    uint16_t notes_bytes;
    uint16_t reserved;
} reservations_book;

typedef struct reservations_update {
    call_request call;
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    uint16_t arrival_min;
    uint8_t party;
    uint8_t fields;
    uint16_t notes_bytes;
    uint8_t reserved[2];
} reservations_update;

typedef struct reservations_cancel {
    call_request call;
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    uint16_t reason_bytes;
    uint8_t reserved[6];
} reservations_cancel;

typedef struct reservations_reinstate {
    call_request call;
    uint8_t reservation[RESERVATIONS_ID_BYTES];
} reservations_reinstate;

typedef struct reservations_answered {
    call_request call;
    uint8_t reservation[RESERVATIONS_ID_BYTES];
    uint8_t event[RESERVATIONS_ID_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    int32_t night;
    uint32_t offset;
    uint32_t change;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t target;
    uint8_t include_cancelled;
    uint8_t field;
    uint8_t reserved[5];
} reservations_answered;

_Static_assert(sizeof(reservations_core) == RESERVATIONS_CORE_BYTES, "reservations_core is 88 bytes");
_Static_assert(sizeof(reservations_cancelled) == RESERVATIONS_CANCELLED_BYTES, "reservations_cancelled is 24 bytes");
_Static_assert(sizeof(reservations_removal) == RESERVATIONS_REMOVAL_BYTES, "reservations_removal is 16 bytes");
_Static_assert(sizeof(reservations_text_set) == RESERVATIONS_TEXT_SET_BYTES, "reservations_text_set is 24 bytes");
_Static_assert(sizeof(reservations_outside) == RESERVATIONS_OUTSIDE_BYTES, "reservations_outside is 32 bytes");
_Static_assert(sizeof(reservations_requested) == RESERVATIONS_REQUESTED_BYTES, "reservations_requested is 80 bytes");
_Static_assert(sizeof(reservations_outcome) == RESERVATIONS_OUTCOME_BYTES, "reservations_outcome is 72 bytes");
_Static_assert(sizeof(reservations_forgotten) == RESERVATIONS_FORGOTTEN_BYTES, "reservations_forgotten is 8 bytes");
_Static_assert(sizeof(reservations_rejected) == RESERVATIONS_REJECTED_BYTES, "reservations_rejected is 24 bytes");
_Static_assert(sizeof(reservations_book) == RESERVATIONS_BOOK_BYTES, "reservations_book is 80 bytes");
_Static_assert(sizeof(reservations_update) == RESERVATIONS_UPDATE_BYTES, "reservations_update is 72 bytes");
_Static_assert(sizeof(reservations_cancel) == RESERVATIONS_CANCEL_BYTES, "reservations_cancel is 56 bytes");
_Static_assert(sizeof(reservations_reinstate) == RESERVATIONS_REINSTATE_BYTES, "reservations_reinstate is 48 bytes");
_Static_assert(sizeof(reservations_answered) == RESERVATIONS_ANSWERED_BYTES, "reservations_answered is 104 bytes");

extern const ev_entry reservations_put_entry;
extern const ev_entry reservations_put_cancelled_entry;
extern const ev_entry reservations_drop_entry;
extern const ev_entry reservations_apply_entry;
extern const ev_entry reservations_fail_entry;
extern const ev_entry reservations_set_entry;
extern const ev_entry reservations_cancelled_at_entry;
extern const ev_entry reservations_text_set_entry;
extern const ev_entry reservations_removed_entry;
extern const ev_entry reservations_changed_outside_entry;
extern const ev_entry reservations_requested_entry;
extern const ev_entry reservations_applied_entry;
extern const ev_entry reservations_failed_entry;
extern const ev_entry reservations_change_forgotten_entry;
extern const ev_entry reservations_rejected_entry;
extern const ev_entry reservations_book_entry;
extern const ev_entry reservations_update_entry;
extern const ev_entry reservations_cancel_entry;
extern const ev_entry reservations_reinstate_entry;
extern const ev_entry reservations_answered_entry;
extern const ev_catalog reservations_catalog;

#endif
