#ifndef SYSTEMS_VENUE_FEEDBACK_CATALOG_FEEDBACK_CATALOG_H
#define SYSTEMS_VENUE_FEEDBACK_CATALOG_FEEDBACK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    FEEDBACK_SCOPE = 5,
    FEEDBACK_OPEN = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 0,
    FEEDBACK_EDIT = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 1,
    FEEDBACK_SET_STATUS = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 2,
    FEEDBACK_COMMENT = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 3,
    FEEDBACK_OPENED = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 4,
    FEEDBACK_EDITED = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 5,
    FEEDBACK_STATUS_SET = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 6,
    FEEDBACK_COMMENTED = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 7,
    FEEDBACK_REJECTED = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 8,
    FEEDBACK_ANSWERED = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 9,
    FEEDBACK_CLOCK_TICK = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 10,
    FEEDBACK_CALL_ASKED = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 11,
    FEEDBACK_CALL_REPLY = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 12,
    FEEDBACK_DECLARE_ROW = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 13,
    FEEDBACK_CLOCK_WAKE = FEEDBACK_SCOPE * EV_SCOPE_KINDS + 14
};

enum { FEEDBACK_ENTRY_COUNT = 15, FEEDBACK_LIBRARY_COUNT = 3, FEEDBACK_TOOLS = 8 };

enum {
    FEEDBACK_TOOL_REQUEST_FEATURE = 0,
    FEEDBACK_TOOL_REPORT_BUG = 1,
    FEEDBACK_TOOL_LIST_REQUESTS = 2,
    FEEDBACK_TOOL_GET_REQUEST = 3,
    FEEDBACK_TOOL_COMMENT_ON_REQUEST = 4,
    FEEDBACK_TOOL_EDIT_REQUEST = 5,
    FEEDBACK_TOOL_WITHDRAW_REQUEST = 6,
    FEEDBACK_TOOL_SET_REQUEST_STATUS = 7,
    FEEDBACK_TOOL_COUNT = 8
};

enum {
    FEEDBACK_CAP = 1024,
    FEEDBACK_COMMENTS_CAP = 4096,
    FEEDBACK_CHANGES_CAP = 4096,
    FEEDBACK_TITLE_MAX = 160,
    FEEDBACK_BODY_MAX = 4096,
    FEEDBACK_COMMENT_MAX = 1024,
    FEEDBACK_NOTE_MAX = 48,
    FEEDBACK_TITLE_BODY_MAX = FEEDBACK_TITLE_MAX + FEEDBACK_BODY_MAX,
    FEEDBACK_ANSWERED_TEXT_MAX = 4096
};

enum {
    FEEDBACK_OPEN_BYTES = 40,
    FEEDBACK_EDIT_BYTES = 48,
    FEEDBACK_SET_STATUS_BYTES = 48,
    FEEDBACK_COMMENT_BYTES = 40,
    FEEDBACK_OPENED_BYTES = 16,
    FEEDBACK_EDITED_BYTES = 16,
    FEEDBACK_STATUS_SET_BYTES = 16,
    FEEDBACK_COMMENTED_BYTES = 16,
    FEEDBACK_REJECTED_BYTES = 8,
    FEEDBACK_ANSWERED_BYTES = 56
};

enum {
    FEEDBACK_OPEN_RESERVED_BYTES = 3,
    FEEDBACK_EDIT_RESERVED_BYTES = 7,
    FEEDBACK_SET_STATUS_RESERVED_BYTES = 5,
    FEEDBACK_ANSWERED_RESERVED_BYTES = 4
};

enum { FEEDBACK_KIND_FEATURE = 1, FEEDBACK_KIND_BUG = 2 };

enum {
    FEEDBACK_STATUS_NEW = 1,
    FEEDBACK_STATUS_ACCEPTED = 2,
    FEEDBACK_STATUS_PLANNED = 3,
    FEEDBACK_STATUS_IN_PROGRESS = 4,
    FEEDBACK_STATUS_DONE = 5,
    FEEDBACK_STATUS_DECLINED = 6,
    FEEDBACK_STATUS_DUPLICATE = 7,
    FEEDBACK_STATUS_WITHDRAWN = 8
};

enum { FEEDBACK_EDITS_TITLE = 1, FEEDBACK_EDITS_BODY = 2, FEEDBACK_EDITS_ALL = 3 };

enum { FEEDBACK_MISSING_TITLE = 1, FEEDBACK_MISSING_BODY = 2, FEEDBACK_MISSING_ALL = 3 };

enum { FEEDBACK_FIELD_NONE = 0, FEEDBACK_FIELD_TITLE = 1, FEEDBACK_FIELD_BODY = 2, FEEDBACK_FIELD_COMMENT = 3 };

enum {
    FEEDBACK_COMMAND_OPEN = 1,
    FEEDBACK_COMMAND_PUT_TEXT = 2,
    FEEDBACK_COMMAND_EDIT = 3,
    FEEDBACK_COMMAND_SET_STATUS = 4,
    FEEDBACK_COMMAND_COMMENT = 5
};

enum {
    FEEDBACK_REJECT_FULL = 1,
    FEEDBACK_REJECT_COMMENTS_FULL = 2,
    FEEDBACK_REJECT_CHANGES_FULL = 3,
    FEEDBACK_REJECT_UNKNOWN = 4,
    FEEDBACK_REJECT_NOBODY = 5,
    FEEDBACK_REJECT_MALFORMED = 6,
    FEEDBACK_REJECT_BAD_KIND = 7,
    FEEDBACK_REJECT_BAD_STATUS = 8,
    FEEDBACK_REJECT_BAD_LENGTH = 9,
    FEEDBACK_REJECT_BAD_TEXT = 10,
    FEEDBACK_REJECT_TEXT_NOT_EXPECTED = 11,
    FEEDBACK_REJECT_NOT_AUTHOR = 12,
    FEEDBACK_REJECT_CLOSED = 13,
    FEEDBACK_REJECT_WITHDRAWN = 14,
    FEEDBACK_REJECT_SAME_STATUS = 15,
    FEEDBACK_REJECT_BAD_DUPLICATE = 16
};

enum {
    FEEDBACK_OUTCOME_READ = 1,
    FEEDBACK_OUTCOME_CHANGED = 2,
    FEEDBACK_OUTCOME_REFUSED = 3,
    FEEDBACK_OUTCOME_BAD_ARGUMENTS = 4
};

enum {
    FEEDBACK_WORD_ANY = 0,
    FEEDBACK_WORD_OPEN = 1,
    FEEDBACK_WORD_IDEA = 2,
    FEEDBACK_WORD_REPORTED = 3,
    FEEDBACK_WORD_ACCEPTED = 4,
    FEEDBACK_WORD_CONFIRMED = 5,
    FEEDBACK_WORD_PLANNED = 6,
    FEEDBACK_WORD_IN_PROGRESS = 7,
    FEEDBACK_WORD_IMPLEMENTED = 8,
    FEEDBACK_WORD_FIXED = 9,
    FEEDBACK_WORD_DECLINED = 10,
    FEEDBACK_WORD_DUPLICATE = 11,
    FEEDBACK_WORD_WITHDRAWN = 12
};

typedef struct feedback_open {
    call_request call;
    uint16_t title_bytes;
    uint16_t body_bytes;
    uint8_t kind;
    uint8_t reserved[FEEDBACK_OPEN_RESERVED_BYTES];
} feedback_open;

typedef struct feedback_edit {
    call_request call;
    uint32_t request;
    uint16_t title_bytes;
    uint16_t body_bytes;
    uint8_t edits;
    uint8_t reserved[FEEDBACK_EDIT_RESERVED_BYTES];
} feedback_edit;

typedef struct feedback_set_status {
    call_request call;
    uint32_t request;
    uint32_t duplicate_of;
    uint16_t note_bytes;
    uint8_t status;
    uint8_t reserved[FEEDBACK_SET_STATUS_RESERVED_BYTES];
} feedback_set_status;

typedef struct feedback_comment {
    call_request call;
    uint32_t request;
    uint16_t text_bytes;
    uint16_t reserved;
} feedback_comment;

typedef struct feedback_opened {
    uint32_t request;
    uint32_t author;
    uint16_t title_bytes;
    uint16_t body_bytes;
    uint8_t kind;
    uint8_t missing;
    uint16_t reserved;
} feedback_opened;

typedef struct feedback_edited {
    uint32_t request;
    uint32_t editor;
    uint16_t title_bytes;
    uint16_t body_bytes;
    uint8_t edits;
    uint8_t missing;
    uint16_t reserved;
} feedback_edited;

typedef struct feedback_status_set {
    uint32_t request;
    uint32_t changer;
    uint32_t duplicate_of;
    uint16_t note_bytes;
    uint8_t status;
    uint8_t from_status;
} feedback_status_set;

typedef struct feedback_commented {
    uint32_t comment;
    uint32_t request;
    uint32_t author;
    uint16_t text_bytes;
    uint8_t missing;
    uint8_t reserved;
} feedback_commented;

typedef struct feedback_rejected {
    uint32_t subject;
    uint8_t command;
    uint8_t reason;
    uint8_t field;
    uint8_t reserved;
} feedback_rejected;

typedef struct feedback_answered {
    call_request call;
    uint32_t request;
    uint32_t position;
    uint32_t duplicate_of;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t word;
    uint8_t kind;
    uint8_t mine;
    uint8_t missing;
    uint8_t reserved[FEEDBACK_ANSWERED_RESERVED_BYTES];
} feedback_answered;

_Static_assert(sizeof(feedback_open) == FEEDBACK_OPEN_BYTES, "feedback.open is 40 bytes");
_Static_assert(offsetof(feedback_open, title_bytes) == 32, "feedback_open.title_bytes is at 32");
_Static_assert(offsetof(feedback_open, body_bytes) == 34, "feedback_open.body_bytes is at 34");
_Static_assert(offsetof(feedback_open, kind) == 36, "feedback_open.kind is at 36");
_Static_assert(offsetof(feedback_open, reserved) == 37, "feedback_open.reserved is at 37");
_Static_assert(sizeof(feedback_edit) == FEEDBACK_EDIT_BYTES, "feedback.edit is 48 bytes");
_Static_assert(offsetof(feedback_edit, request) == 32, "feedback_edit.request is at 32");
_Static_assert(offsetof(feedback_edit, title_bytes) == 36, "feedback_edit.title_bytes is at 36");
_Static_assert(offsetof(feedback_edit, body_bytes) == 38, "feedback_edit.body_bytes is at 38");
_Static_assert(offsetof(feedback_edit, edits) == 40, "feedback_edit.edits is at 40");
_Static_assert(offsetof(feedback_edit, reserved) == 41, "feedback_edit.reserved is at 41");
_Static_assert(sizeof(feedback_set_status) == FEEDBACK_SET_STATUS_BYTES, "feedback.set_status is 48 bytes");
_Static_assert(offsetof(feedback_set_status, request) == 32, "feedback_set_status.request is at 32");
_Static_assert(offsetof(feedback_set_status, duplicate_of) == 36, "feedback_set_status.duplicate_of is at 36");
_Static_assert(offsetof(feedback_set_status, note_bytes) == 40, "feedback_set_status.note_bytes is at 40");
_Static_assert(offsetof(feedback_set_status, status) == 42, "feedback_set_status.status is at 42");
_Static_assert(offsetof(feedback_set_status, reserved) == 43, "feedback_set_status.reserved is at 43");
_Static_assert(sizeof(feedback_comment) == FEEDBACK_COMMENT_BYTES, "feedback.comment is 40 bytes");
_Static_assert(offsetof(feedback_comment, request) == 32, "feedback_comment.request is at 32");
_Static_assert(offsetof(feedback_comment, text_bytes) == 36, "feedback_comment.text_bytes is at 36");
_Static_assert(offsetof(feedback_comment, reserved) == 38, "feedback_comment.reserved is at 38");
_Static_assert(sizeof(feedback_opened) == FEEDBACK_OPENED_BYTES, "feedback.opened is 16 bytes");
_Static_assert(offsetof(feedback_opened, author) == 4, "feedback_opened.author is at 4");
_Static_assert(offsetof(feedback_opened, title_bytes) == 8, "feedback_opened.title_bytes is at 8");
_Static_assert(offsetof(feedback_opened, body_bytes) == 10, "feedback_opened.body_bytes is at 10");
_Static_assert(offsetof(feedback_opened, kind) == 12, "feedback_opened.kind is at 12");
_Static_assert(offsetof(feedback_opened, missing) == 13, "feedback_opened.missing is at 13");
_Static_assert(offsetof(feedback_opened, reserved) == 14, "feedback_opened.reserved is at 14");
_Static_assert(sizeof(feedback_edited) == FEEDBACK_EDITED_BYTES, "feedback.edited is 16 bytes");
_Static_assert(offsetof(feedback_edited, editor) == 4, "feedback_edited.editor is at 4");
_Static_assert(offsetof(feedback_edited, title_bytes) == 8, "feedback_edited.title_bytes is at 8");
_Static_assert(offsetof(feedback_edited, body_bytes) == 10, "feedback_edited.body_bytes is at 10");
_Static_assert(offsetof(feedback_edited, edits) == 12, "feedback_edited.edits is at 12");
_Static_assert(offsetof(feedback_edited, missing) == 13, "feedback_edited.missing is at 13");
_Static_assert(offsetof(feedback_edited, reserved) == 14, "feedback_edited.reserved is at 14");
_Static_assert(sizeof(feedback_status_set) == FEEDBACK_STATUS_SET_BYTES, "feedback.status_set is 16 bytes");
_Static_assert(offsetof(feedback_status_set, changer) == 4, "feedback_status_set.changer is at 4");
_Static_assert(offsetof(feedback_status_set, duplicate_of) == 8, "feedback_status_set.duplicate_of is at 8");
_Static_assert(offsetof(feedback_status_set, note_bytes) == 12, "feedback_status_set.note_bytes is at 12");
_Static_assert(offsetof(feedback_status_set, status) == 14, "feedback_status_set.status is at 14");
_Static_assert(offsetof(feedback_status_set, from_status) == 15, "feedback_status_set.from_status is at 15");
_Static_assert(sizeof(feedback_commented) == FEEDBACK_COMMENTED_BYTES, "feedback.commented is 16 bytes");
_Static_assert(offsetof(feedback_commented, request) == 4, "feedback_commented.request is at 4");
_Static_assert(offsetof(feedback_commented, author) == 8, "feedback_commented.author is at 8");
_Static_assert(offsetof(feedback_commented, text_bytes) == 12, "feedback_commented.text_bytes is at 12");
_Static_assert(offsetof(feedback_commented, missing) == 14, "feedback_commented.missing is at 14");
_Static_assert(offsetof(feedback_commented, reserved) == 15, "feedback_commented.reserved is at 15");
_Static_assert(sizeof(feedback_rejected) == FEEDBACK_REJECTED_BYTES, "feedback.rejected is 8 bytes");
_Static_assert(offsetof(feedback_rejected, command) == 4, "feedback_rejected.command is at 4");
_Static_assert(offsetof(feedback_rejected, reason) == 5, "feedback_rejected.reason is at 5");
_Static_assert(offsetof(feedback_rejected, field) == 6, "feedback_rejected.field is at 6");
_Static_assert(offsetof(feedback_rejected, reserved) == 7, "feedback_rejected.reserved is at 7");
_Static_assert(sizeof(feedback_answered) == FEEDBACK_ANSWERED_BYTES, "feedback.answered is 56 bytes");
_Static_assert(offsetof(feedback_answered, request) == 32, "feedback_answered.request is at 32");
_Static_assert(offsetof(feedback_answered, position) == 36, "feedback_answered.position is at 36");
_Static_assert(offsetof(feedback_answered, duplicate_of) == 40, "feedback_answered.duplicate_of is at 40");
_Static_assert(offsetof(feedback_answered, text_bytes) == 44, "feedback_answered.text_bytes is at 44");
_Static_assert(offsetof(feedback_answered, outcome) == 46, "feedback_answered.outcome is at 46");
_Static_assert(offsetof(feedback_answered, reason) == 47, "feedback_answered.reason is at 47");
_Static_assert(offsetof(feedback_answered, word) == 48, "feedback_answered.word is at 48");
_Static_assert(offsetof(feedback_answered, kind) == 49, "feedback_answered.kind is at 49");
_Static_assert(offsetof(feedback_answered, mine) == 50, "feedback_answered.mine is at 50");
_Static_assert(offsetof(feedback_answered, missing) == 51, "feedback_answered.missing is at 51");
_Static_assert(offsetof(feedback_answered, reserved) == 52, "feedback_answered.reserved is at 52");

extern const ev_entry feedback_open_entry;
extern const ev_entry feedback_edit_entry;
extern const ev_entry feedback_set_status_entry;
extern const ev_entry feedback_comment_entry;
extern const ev_entry feedback_opened_entry;
extern const ev_entry feedback_edited_entry;
extern const ev_entry feedback_status_set_entry;
extern const ev_entry feedback_commented_entry;
extern const ev_entry feedback_rejected_entry;
extern const ev_entry feedback_answered_entry;
extern const ev_catalog feedback_catalog;
extern const declare_tool feedback_rows[];
extern const declare_table feedback_table;

#endif
