#ifndef TOOLS_CONVERT_VENUE_OLD_OLD_FEEDBACK_H
#define TOOLS_CONVERT_VENUE_OLD_OLD_FEEDBACK_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_REQUESTS_NOTE_BYTES = 48,
    OLD_REQUESTS_PART_BYTES = 52,
    OLD_REQUESTS_OWNER_BYTES = 16,
    OLD_REQUESTS_TITLE_MAX = 160,
    OLD_REQUESTS_BODY_MAX = 4096,
    OLD_REQUESTS_COMMENT_MAX = 1024,
    OLD_REQUESTS_VERSION = 1
};

enum {
    OLD_REQUESTS_OPEN = 0x0300,
    OLD_REQUESTS_COMMENT = 0x0304,
    OLD_REQUESTS_OPENED = 0x0340,
    OLD_REQUESTS_TITLE_PART = 0x0341,
    OLD_REQUESTS_BODY_PART = 0x0342,
    OLD_REQUESTS_EDITED = 0x0343,
    OLD_REQUESTS_STATUS_SET = 0x0344,
    OLD_REQUESTS_COMMENTED = 0x0345,
    OLD_REQUESTS_COMMENT_PART = 0x0346,
    OLD_REQUESTS_REJECTED = 0x0347
};

enum { OLD_REQUESTS_FIELD_TITLE = 1, OLD_REQUESTS_FIELD_BODY = 2, OLD_REQUESTS_FIELD_COMMENT = 3 };

enum { OLD_REQUESTS_EDITS_TITLE = 1, OLD_REQUESTS_EDITS_BODY = 2 };

typedef struct old_requests_open_t {
    int64_t at_utc;
    uint32_t request_id;
    uint32_t author;
    uint16_t title_len;
    uint16_t body_len;
    uint8_t kind;
    uint8_t reserved[3];
} old_requests_open_t;

typedef struct old_requests_edit_t {
    int64_t at_utc;
    uint32_t request;
    uint32_t person;
    uint16_t title_len;
    uint16_t body_len;
    uint8_t edits;
    uint8_t reserved[3];
} old_requests_edit_t;

typedef struct old_requests_status_t {
    int64_t at_utc;
    uint32_t request;
    uint32_t person;
    uint32_t duplicate_of;
    uint8_t status;
    uint8_t from;
    uint8_t note_len;
    uint8_t reserved;
    char note[OLD_REQUESTS_NOTE_BYTES];
} old_requests_status_t;

typedef struct old_requests_comment_t {
    int64_t at_utc;
    uint32_t comment_id;
    uint32_t request;
    uint32_t author;
    uint16_t len;
    uint16_t reserved;
} old_requests_comment_t;

typedef struct old_requests_rejected_t {
    uint32_t subject;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
} old_requests_rejected_t;

typedef struct old_requests_part_t {
    uint8_t owner[OLD_REQUESTS_OWNER_BYTES];
    uint8_t field;
    uint8_t part;
    uint8_t parts;
    uint8_t length;
    char text[OLD_REQUESTS_PART_BYTES];
} old_requests_part_t;

_Static_assert(sizeof(old_requests_open_t) == 24, "the old open payload is 24 bytes");
_Static_assert(offsetof(old_requests_open_t, request_id) == 8, "old_requests_open_t.request_id is at 8");
_Static_assert(offsetof(old_requests_open_t, author) == 12, "old_requests_open_t.author is at 12");
_Static_assert(offsetof(old_requests_open_t, title_len) == 16, "old_requests_open_t.title_len is at 16");
_Static_assert(offsetof(old_requests_open_t, body_len) == 18, "old_requests_open_t.body_len is at 18");
_Static_assert(offsetof(old_requests_open_t, kind) == 20, "old_requests_open_t.kind is at 20");
_Static_assert(offsetof(old_requests_open_t, reserved) == 21, "old_requests_open_t.reserved is at 21");
_Static_assert(sizeof(old_requests_edit_t) == 24, "the old edit payload is 24 bytes");
_Static_assert(offsetof(old_requests_edit_t, request) == 8, "old_requests_edit_t.request is at 8");
_Static_assert(offsetof(old_requests_edit_t, person) == 12, "old_requests_edit_t.person is at 12");
_Static_assert(offsetof(old_requests_edit_t, title_len) == 16, "old_requests_edit_t.title_len is at 16");
_Static_assert(offsetof(old_requests_edit_t, body_len) == 18, "old_requests_edit_t.body_len is at 18");
_Static_assert(offsetof(old_requests_edit_t, edits) == 20, "old_requests_edit_t.edits is at 20");
_Static_assert(offsetof(old_requests_edit_t, reserved) == 21, "old_requests_edit_t.reserved is at 21");
_Static_assert(sizeof(old_requests_status_t) == 72, "the old status payload is 72 bytes");
_Static_assert(offsetof(old_requests_status_t, request) == 8, "old_requests_status_t.request is at 8");
_Static_assert(offsetof(old_requests_status_t, person) == 12, "old_requests_status_t.person is at 12");
_Static_assert(offsetof(old_requests_status_t, duplicate_of) == 16, "old_requests_status_t.duplicate_of is at 16");
_Static_assert(offsetof(old_requests_status_t, status) == 20, "old_requests_status_t.status is at 20");
_Static_assert(offsetof(old_requests_status_t, from) == 21, "old_requests_status_t.from is at 21");
_Static_assert(offsetof(old_requests_status_t, note_len) == 22, "old_requests_status_t.note_len is at 22");
_Static_assert(offsetof(old_requests_status_t, note) == 24, "old_requests_status_t.note is at 24");
_Static_assert(sizeof(old_requests_comment_t) == 24, "the old comment payload is 24 bytes");
_Static_assert(offsetof(old_requests_comment_t, comment_id) == 8, "old_requests_comment_t.comment_id is at 8");
_Static_assert(offsetof(old_requests_comment_t, request) == 12, "old_requests_comment_t.request is at 12");
_Static_assert(offsetof(old_requests_comment_t, author) == 16, "old_requests_comment_t.author is at 16");
_Static_assert(offsetof(old_requests_comment_t, len) == 20, "old_requests_comment_t.len is at 20");
_Static_assert(offsetof(old_requests_comment_t, reserved) == 22, "old_requests_comment_t.reserved is at 22");
_Static_assert(sizeof(old_requests_rejected_t) == 8, "the old rejection is 8 bytes");
_Static_assert(offsetof(old_requests_rejected_t, command) == 4, "old_requests_rejected_t.command is at 4");
_Static_assert(offsetof(old_requests_rejected_t, reason) == 6, "old_requests_rejected_t.reason is at 6");
_Static_assert(offsetof(old_requests_rejected_t, field) == 7, "old_requests_rejected_t.field is at 7");
_Static_assert(sizeof(old_requests_part_t) == 72, "the old text part is 72 bytes");
_Static_assert(offsetof(old_requests_part_t, field) == 16, "old_requests_part_t.field is at 16");
_Static_assert(offsetof(old_requests_part_t, length) == 19, "old_requests_part_t.length is at 19");
_Static_assert(offsetof(old_requests_part_t, text) == 20, "old_requests_part_t.text is at 20");

#endif
