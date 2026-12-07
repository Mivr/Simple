#ifndef SYSTEMS_FRONT_NOTIFY_CATALOG_NOTIFY_CATALOG_H
#define SYSTEMS_FRONT_NOTIFY_CATALOG_NOTIFY_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    NOTIFY_SCOPE = 2,
    NOTIFY_RAISE = NOTIFY_SCOPE * EV_SCOPE_KINDS + 0,
    NOTIFY_OPENED = NOTIFY_SCOPE * EV_SCOPE_KINDS + 1,
    NOTIFY_REJECTED = NOTIFY_SCOPE * EV_SCOPE_KINDS + 2,
    NOTIFY_REFUSED = NOTIFY_SCOPE * EV_SCOPE_KINDS + 3,
    NOTIFY_DONE = NOTIFY_SCOPE * EV_SCOPE_KINDS + 4,
    NOTIFY_MARK_DONE = NOTIFY_SCOPE * EV_SCOPE_KINDS + 5,
    NOTIFY_ANSWERED = NOTIFY_SCOPE * EV_SCOPE_KINDS + 6,
    NOTIFY_IMPORTED_CALL = NOTIFY_SCOPE * EV_SCOPE_KINDS + 7
};

enum { NOTIFY_ENTRY_COUNT = 8, NOTIFY_LIBRARY_COUNT = 0, NOTIFY_DONE_RESERVED_BYTES = 6 };

enum {
    NOTIFY_CAP = 2048,
    NOTIFY_SUBJECT_BYTES = 16,
    NOTIFY_TITLE_MAX = 32,
    NOTIFY_NOTE_MAX = 160,
    NOTIFY_ANSWERED_TEXT_MAX = 4096,
    NOTIFY_RAISE_BYTES = 32,
    NOTIFY_OPENED_BYTES = 32,
    NOTIFY_REJECTED_BYTES = 24,
    NOTIFY_REFUSED_BYTES = 8,
    NOTIFY_DONE_BYTES = 16,
    NOTIFY_MARK_DONE_BYTES = 40,
    NOTIFY_ANSWERED_BYTES = 56,
    NOTIFY_IMPORTED_CALL_BYTES = 8
};

enum {
    NOTIFY_KIND_LABOUR_FINDING = 0x0601,
    NOTIFY_KIND_SCHEDULE_UNAPPROVED = 0x0602,
    NOTIFY_KIND_COVERAGE = 0x0603,
    NOTIFY_KIND_PAYMENT_OVERDUE = 0x0C01,
    NOTIFY_KIND_CARD_GAP = 0x0C02,
    NOTIFY_KIND_ADAPTER_FAILING = 0x0D01,
    NOTIFY_KIND_INVOICE_UNPAID = 0x0E01,
    NOTIFY_KIND_STATEMENT_MISSING = 0x1001,
    NOTIFY_KIND_FISCAL_MISSING = 0x1002,
    NOTIFY_KIND_UNMATCHED = 0x1003,
    NOTIFY_KIND_MONTH_OPEN = 0x1004,
    NOTIFY_KIND_CLOSED_CHANGED = 0x1005,
    NOTIFY_KIND_FIRST = NOTIFY_KIND_LABOUR_FINDING,
    NOTIFY_KIND_LAST = NOTIFY_KIND_CLOSED_CHANGED
};

enum {
    NOTIFY_REQUEST_MARK_DONE = 1,
    NOTIFY_REQUEST_PUT_NOTE = 2
};

enum {
    NOTIFY_REJECT_BAD_FIELD = 1,
    NOTIFY_REJECT_UNKNOWN = 2,
    NOTIFY_REJECT_NOTES_FULL = 3,
    NOTIFY_REJECT_NOT_DONE = 4,
    NOTIFY_REJECT_NO_NOTE = 5,
    NOTIFY_REJECT_NOTE_ORDER = 6,
    NOTIFY_REJECT_NOTE_LENGTH = 7,
    NOTIFY_REJECT_NOTE_DONE = 8,
    NOTIFY_REJECT_LIST_FULL = 9
};

enum {
    NOTIFY_OUTCOME_READ = 1,
    NOTIFY_OUTCOME_CHANGED = 2,
    NOTIFY_OUTCOME_UNCHANGED = 3,
    NOTIFY_OUTCOME_REFUSED = 4,
    NOTIFY_OUTCOME_BAD_ARGUMENTS = 5
};

enum { NOTIFY_SHOW_NONE = 0, NOTIFY_SHOW_OPEN = 1, NOTIFY_SHOW_DONE = 2, NOTIFY_SHOW_ALL = 3 };

typedef struct notify_raise {
    uint16_t kind;
    uint16_t title_bytes;
    int32_t night;
    int64_t amount_cents;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
} notify_raise;

typedef struct notify_opened {
    uint16_t kind;
    uint16_t title_bytes;
    int32_t night;
    int64_t amount_cents;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
} notify_opened;

typedef struct notify_rejected {
    uint32_t notification;
    uint16_t kind;
    uint8_t reason;
    uint8_t reserved;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
} notify_rejected;

typedef struct notify_refused {
    uint32_t notification;
    uint8_t request;
    uint8_t reason;
    uint16_t reserved;
} notify_refused;

typedef struct notify_done {
    uint32_t notification;
    uint32_t person;
    uint16_t note_bytes;
    uint8_t reserved[NOTIFY_DONE_RESERVED_BYTES];
} notify_done;

typedef struct notify_mark_done {
    call_request call;
    uint32_t notification;
    uint16_t note_bytes;
    uint16_t reserved;
} notify_mark_done;

typedef struct notify_answered {
    call_request call;
    uint32_t notification;
    int32_t from_day;
    int32_t to_day;
    uint16_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t show;
    uint8_t note_given;
    uint32_t reserved;
} notify_answered;

typedef struct notify_imported_call {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
} notify_imported_call;

_Static_assert(sizeof(notify_raise) == NOTIFY_RAISE_BYTES, "notify.raise is 32 bytes");
_Static_assert(offsetof(notify_raise, title_bytes) == 2, "notify_raise.title_bytes is at 2");
_Static_assert(offsetof(notify_raise, night) == 4, "notify_raise.night is at 4");
_Static_assert(offsetof(notify_raise, amount_cents) == 8, "notify_raise.amount_cents is at 8");
_Static_assert(offsetof(notify_raise, subject) == 16, "notify_raise.subject is at 16");
_Static_assert(sizeof(notify_opened) == NOTIFY_OPENED_BYTES, "notify.opened is 32 bytes");
_Static_assert(offsetof(notify_opened, title_bytes) == 2, "notify_opened.title_bytes is at 2");
_Static_assert(offsetof(notify_opened, night) == 4, "notify_opened.night is at 4");
_Static_assert(offsetof(notify_opened, amount_cents) == 8, "notify_opened.amount_cents is at 8");
_Static_assert(offsetof(notify_opened, subject) == 16, "notify_opened.subject is at 16");
_Static_assert(sizeof(notify_rejected) == NOTIFY_REJECTED_BYTES, "notify.rejected is 24 bytes");
_Static_assert(offsetof(notify_rejected, kind) == 4, "notify_rejected.kind is at 4");
_Static_assert(offsetof(notify_rejected, reason) == 6, "notify_rejected.reason is at 6");
_Static_assert(offsetof(notify_rejected, reserved) == 7, "notify_rejected.reserved is at 7");
_Static_assert(offsetof(notify_rejected, subject) == 8, "notify_rejected.subject is at 8");
_Static_assert(sizeof(notify_refused) == NOTIFY_REFUSED_BYTES, "notify.refused is 8 bytes");
_Static_assert(offsetof(notify_refused, request) == 4, "notify_refused.request is at 4");
_Static_assert(offsetof(notify_refused, reason) == 5, "notify_refused.reason is at 5");
_Static_assert(offsetof(notify_refused, reserved) == 6, "notify_refused.reserved is at 6");
_Static_assert(sizeof(notify_done) == NOTIFY_DONE_BYTES, "notify.done is 16 bytes");
_Static_assert(offsetof(notify_done, person) == 4, "notify_done.person is at 4");
_Static_assert(offsetof(notify_done, note_bytes) == 8, "notify_done.note_bytes is at 8");
_Static_assert(offsetof(notify_done, reserved) == 10, "notify_done.reserved is at 10");
_Static_assert(sizeof(notify_mark_done) == NOTIFY_MARK_DONE_BYTES, "notify.mark_done is 40 bytes");
_Static_assert(offsetof(notify_mark_done, notification) == 32, "notify_mark_done.notification is at 32");
_Static_assert(offsetof(notify_mark_done, note_bytes) == 36, "notify_mark_done.note_bytes is at 36");
_Static_assert(offsetof(notify_mark_done, reserved) == 38, "notify_mark_done.reserved is at 38");
_Static_assert(sizeof(notify_answered) == NOTIFY_ANSWERED_BYTES, "notify.answered is 56 bytes");
_Static_assert(offsetof(notify_answered, notification) == 32, "notify_answered.notification is at 32");
_Static_assert(offsetof(notify_answered, from_day) == 36, "notify_answered.from_day is at 36");
_Static_assert(offsetof(notify_answered, to_day) == 40, "notify_answered.to_day is at 40");
_Static_assert(offsetof(notify_answered, offset) == 44, "notify_answered.offset is at 44");
_Static_assert(offsetof(notify_answered, text_bytes) == 46, "notify_answered.text_bytes is at 46");
_Static_assert(offsetof(notify_answered, outcome) == 48, "notify_answered.outcome is at 48");
_Static_assert(offsetof(notify_answered, reason) == 49, "notify_answered.reason is at 49");
_Static_assert(offsetof(notify_answered, show) == 50, "notify_answered.show is at 50");
_Static_assert(offsetof(notify_answered, note_given) == 51, "notify_answered.note_given is at 51");
_Static_assert(offsetof(notify_answered, reserved) == 52, "notify_answered.reserved is at 52");
_Static_assert(sizeof(notify_imported_call) == NOTIFY_IMPORTED_CALL_BYTES, "notify.imported_call is 8 bytes");
_Static_assert(offsetof(notify_imported_call, toolset) == 4, "notify_imported_call.toolset is at 4");
_Static_assert(offsetof(notify_imported_call, tool) == 6, "notify_imported_call.tool is at 6");

extern const ev_entry notify_raise_entry;
extern const ev_entry notify_opened_entry;
extern const ev_entry notify_rejected_entry;
extern const ev_entry notify_refused_entry;
extern const ev_entry notify_done_entry;
extern const ev_entry notify_mark_done_entry;
extern const ev_entry notify_answered_entry;
extern const ev_entry notify_imported_call_entry;
extern const ev_catalog notify_catalog;

#endif
