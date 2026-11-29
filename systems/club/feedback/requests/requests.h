#ifndef REQUESTS_H
#define REQUESTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    REQUESTS_CAP = 1024,
    REQUESTS_COMMENTS_CAP = 4096,
    REQUESTS_CHANGES_CAP = 4096,
    REQUESTS_TITLE_MAX = 160,
    REQUESTS_BODY_MAX = 4096,
    REQUESTS_COMMENT_MAX = 1024,
    REQUESTS_NOTE_MAX = 48
};

enum {
    REQUESTS_SLICE_LIST = CLUB_SLICE_FEEDBACK,
    REQUESTS_SLICE_BODIES,
    REQUESTS_SLICE_COMMENTS,
    REQUESTS_SLICE_HISTORY
};

enum {
    REQUESTS_OPEN = CLUB_BASE_FEEDBACK + CLUB_COMMANDS_AT,
    REQUESTS_PUT_TEXT,
    REQUESTS_EDIT,
    REQUESTS_SET_STATUS,
    REQUESTS_COMMENT,
    REQUESTS_OPENED = CLUB_BASE_FEEDBACK + CLUB_FACTS_AT,
    REQUESTS_TITLE_PART,
    REQUESTS_BODY_PART,
    REQUESTS_EDITED,
    REQUESTS_STATUS_SET,
    REQUESTS_COMMENTED,
    REQUESTS_COMMENT_PART,
    REQUESTS_REJECTED
};

enum { REQUESTS_FEATURE = 1, REQUESTS_BUG = 2 };

enum {
    REQUESTS_STATUS_NEW = 1,
    REQUESTS_STATUS_ACCEPTED = 2,
    REQUESTS_STATUS_PLANNED = 3,
    REQUESTS_STATUS_IN_PROGRESS = 4,
    REQUESTS_STATUS_DONE = 5,
    REQUESTS_STATUS_DECLINED = 6,
    REQUESTS_STATUS_DUPLICATE = 7,
    REQUESTS_STATUS_WITHDRAWN = 8,
    REQUESTS_STATUS_LAST = REQUESTS_STATUS_WITHDRAWN
};

enum { REQUESTS_OPEN_STATUSES = 0x1E, REQUESTS_ALL_STATUSES = 0x1FE };

enum { REQUESTS_FIELD_TITLE = 1, REQUESTS_FIELD_BODY = 2, REQUESTS_FIELD_COMMENT = 3 };

enum { REQUESTS_EDITS_TITLE = 1, REQUESTS_EDITS_BODY = 2 };

enum {
    REQUESTS_REJECT_FULL = 1,
    REQUESTS_REJECT_COMMENTS_FULL = 2,
    REQUESTS_REJECT_CHANGES_FULL = 3,
    REQUESTS_REJECT_UNKNOWN = 4,
    REQUESTS_REJECT_NOBODY = 5,
    REQUESTS_REJECT_MALFORMED = 6,
    REQUESTS_REJECT_BAD_KIND = 7,
    REQUESTS_REJECT_BAD_STATUS = 8,
    REQUESTS_REJECT_BAD_LENGTH = 9,
    REQUESTS_REJECT_BAD_TEXT = 10,
    REQUESTS_REJECT_TEXT_NOT_EXPECTED = 11,
    REQUESTS_REJECT_NOT_AUTHOR = 12,
    REQUESTS_REJECT_CLOSED = 13,
    REQUESTS_REJECT_WITHDRAWN = 14,
    REQUESTS_REJECT_SAME_STATUS = 15,
    REQUESTS_REJECT_BAD_DUPLICATE = 16
};

typedef struct {
    int64_t at;
    uint32_t id;
    uint32_t author;
    uint16_t title_len;
    uint16_t body_len;
    uint8_t kind;
    uint8_t reserved[3];
} requests_open_t;

typedef struct {
    int64_t at;
    uint32_t request;
    uint32_t by;
    uint16_t title_len;
    uint16_t body_len;
    uint8_t edits;
    uint8_t reserved[3];
} requests_edit_t;

typedef struct {
    int64_t at;
    uint32_t request;
    uint32_t by;
    uint32_t duplicate_of;
    uint8_t status;
    uint8_t from;
    uint8_t note_len;
    uint8_t reserved;
    char note[REQUESTS_NOTE_MAX];
} requests_status_t;

typedef struct {
    int64_t at;
    uint32_t id;
    uint32_t request;
    uint32_t author;
    uint16_t len;
    uint16_t reserved;
} requests_comment_t;

typedef struct {
    uint32_t subject;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
} requests_rejected_t;

_Static_assert(sizeof(requests_open_t) == 24, "REQUESTS_OPEN / REQUESTS_OPENED payload is 24 bytes");
_Static_assert(offsetof(requests_open_t, id) == 8, "requests_open_t has no implicit padding");
_Static_assert(offsetof(requests_open_t, author) == 12, "requests_open_t has no implicit padding");
_Static_assert(offsetof(requests_open_t, title_len) == 16, "requests_open_t has no implicit padding");
_Static_assert(offsetof(requests_open_t, body_len) == 18, "requests_open_t has no implicit padding");
_Static_assert(offsetof(requests_open_t, kind) == 20, "requests_open_t has no implicit padding");
_Static_assert(offsetof(requests_open_t, reserved) == 21, "requests_open_t has no implicit padding");
_Static_assert(sizeof(requests_edit_t) == 24, "REQUESTS_EDIT / REQUESTS_EDITED payload is 24 bytes");
_Static_assert(offsetof(requests_edit_t, request) == 8, "requests_edit_t has no implicit padding");
_Static_assert(offsetof(requests_edit_t, by) == 12, "requests_edit_t has no implicit padding");
_Static_assert(offsetof(requests_edit_t, title_len) == 16, "requests_edit_t has no implicit padding");
_Static_assert(offsetof(requests_edit_t, body_len) == 18, "requests_edit_t has no implicit padding");
_Static_assert(offsetof(requests_edit_t, edits) == 20, "requests_edit_t has no implicit padding");
_Static_assert(offsetof(requests_edit_t, reserved) == 21, "requests_edit_t has no implicit padding");
_Static_assert(sizeof(requests_status_t) == 72, "REQUESTS_SET_STATUS / REQUESTS_STATUS_SET payload is 72 bytes");
_Static_assert(offsetof(requests_status_t, request) == 8, "requests_status_t has no implicit padding");
_Static_assert(offsetof(requests_status_t, by) == 12, "requests_status_t has no implicit padding");
_Static_assert(offsetof(requests_status_t, duplicate_of) == 16, "requests_status_t has no implicit padding");
_Static_assert(offsetof(requests_status_t, status) == 20, "requests_status_t has no implicit padding");
_Static_assert(offsetof(requests_status_t, from) == 21, "requests_status_t has no implicit padding");
_Static_assert(offsetof(requests_status_t, note_len) == 22, "requests_status_t has no implicit padding");
_Static_assert(offsetof(requests_status_t, note) == 24, "requests_status_t has no implicit padding");
_Static_assert(sizeof(requests_comment_t) == 24, "REQUESTS_COMMENT / REQUESTS_COMMENTED payload is 24 bytes");
_Static_assert(offsetof(requests_comment_t, id) == 8, "requests_comment_t has no implicit padding");
_Static_assert(offsetof(requests_comment_t, request) == 12, "requests_comment_t has no implicit padding");
_Static_assert(offsetof(requests_comment_t, author) == 16, "requests_comment_t has no implicit padding");
_Static_assert(offsetof(requests_comment_t, len) == 20, "requests_comment_t has no implicit padding");
_Static_assert(offsetof(requests_comment_t, reserved) == 22, "requests_comment_t has no implicit padding");
_Static_assert(sizeof(requests_rejected_t) == 8, "REQUESTS_REJECTED payload is 8 bytes");
_Static_assert(offsetof(requests_rejected_t, command) == 4, "requests_rejected_t has no implicit padding");
_Static_assert(offsetof(requests_rejected_t, reason) == 6, "requests_rejected_t has no implicit padding");
_Static_assert(offsetof(requests_rejected_t, field) == 7, "requests_rejected_t has no implicit padding");
_Static_assert(REQUESTS_TITLE_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "a title fits textparts");
_Static_assert(REQUESTS_BODY_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "a body fits textparts");
_Static_assert(REQUESTS_COMMENT_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "a comment fits textparts");
_Static_assert(REQUESTS_CAP <= UINT16_MAX && REQUESTS_COMMENTS_CAP <= UINT16_MAX, "counters fit uint16_t");

typedef struct {
    int64_t created_utc;
    int64_t changed_utc;
    int64_t edited_utc;
    int64_t commented_utc;
    uint32_t author;
    uint32_t changed_by;
    uint32_t duplicate_of;
    uint16_t n_comments;
    uint16_t title_len;
    textparts_state_t title_state;
    uint8_t kind;
    uint8_t status;
    uint8_t prev_status;
    uint8_t reserved;
    char title[REQUESTS_TITLE_MAX];
} requests_entry_t;

typedef struct {
    requests_entry_t req[REQUESTS_CAP];
    uint32_t n_requests;
    uint32_t n_rejected;
} requests_slice_t;

typedef struct {
    uint16_t len;
    uint16_t reserved;
    textparts_state_t state;
    char text[REQUESTS_BODY_MAX];
} requests_body_t;

typedef struct {
    requests_body_t body[REQUESTS_CAP];
} requests_bodies_t;

typedef struct {
    int64_t at;
    uint32_t request;
    uint32_t author;
    uint16_t len;
    uint16_t reserved;
    textparts_state_t state;
    char text[REQUESTS_COMMENT_MAX];
} requests_comment_entry_t;

typedef struct {
    requests_comment_entry_t comment[REQUESTS_COMMENTS_CAP];
    uint32_t n_comments;
    uint32_t reserved;
} requests_comments_t;

typedef struct {
    int64_t at;
    uint32_t request;
    uint32_t by;
    uint32_t duplicate_of;
    uint8_t status;
    uint8_t from;
    uint8_t note_len;
    uint8_t edits;
    char note[REQUESTS_NOTE_MAX];
} requests_change_t;

typedef struct {
    requests_change_t change[REQUESTS_CHANGES_CAP];
    uint32_t n_changes;
    uint32_t reserved;
} requests_history_t;

_Static_assert(sizeof(textparts_state_t) == 4, "a text state is 4 bytes");
_Static_assert(sizeof(requests_entry_t) == 216, "a request entry is 216 bytes");
_Static_assert(offsetof(requests_entry_t, title_state) == 48, "requests_entry_t has no implicit padding");
_Static_assert(offsetof(requests_entry_t, title) == 56, "requests_entry_t has no implicit padding");
_Static_assert(sizeof(requests_slice_t) == 221192, "the list slice is 221192 bytes");
_Static_assert(sizeof(requests_body_t) == 4104, "a body entry is 4104 bytes");
_Static_assert(sizeof(requests_bodies_t) == 4202496, "the bodies slice is 4202496 bytes");
_Static_assert(sizeof(requests_comment_entry_t) == 1048, "a comment entry is 1048 bytes");
_Static_assert(offsetof(requests_comment_entry_t, state) == 20, "requests_comment_entry_t has no implicit padding");
_Static_assert(sizeof(requests_comments_t) == 4292616, "the comments slice is 4292616 bytes");
_Static_assert(sizeof(requests_change_t) == 72, "a change entry is 72 bytes");
_Static_assert(offsetof(requests_change_t, edits) == 23, "requests_change_t has no implicit padding");
_Static_assert(sizeof(requests_history_t) == 294920, "the history slice is 294920 bytes");

typedef struct {
    uint32_t author;
    uint16_t statuses;
    uint8_t kind;
    uint8_t reserved;
} requests_filter_t;

_Static_assert(sizeof(requests_filter_t) == 8, "requests_filter_t has no implicit padding");

extern const ev_type_t requests_types[];
extern const size_t requests_n_types;
extern const club_module_t requests_module;

const ev_type_t *requests_row(uint16_t id);

void requests_fold_list(void *slice, const ev_t *e);
void requests_fold_bodies(void *slice, const ev_t *e);
void requests_fold_comments(void *slice, const ev_t *e);
void requests_fold_history(void *slice, const ev_t *e);
void requests_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

bool requests_is_open(uint8_t status);
uint32_t requests_count(const requests_slice_t *s);
const requests_entry_t *requests_get(const requests_slice_t *s, uint32_t id);
bool requests_title_complete(const requests_slice_t *s, uint32_t id);
core_str_t requests_title(const requests_slice_t *s, uint32_t id);
bool requests_body_complete(const requests_bodies_t *b, uint32_t id);
core_str_t requests_body(const requests_bodies_t *b, uint32_t id);
size_t requests_list(const requests_slice_t *s, const requests_filter_t *f, size_t skip, uint32_t *out, size_t cap,
                     size_t *total);
size_t requests_changes(const requests_history_t *h, uint32_t request, size_t skip, const requests_change_t **out,
                        size_t cap, size_t *total);
size_t requests_comments_of(const requests_comments_t *c, uint32_t request, size_t skip,
                            const requests_comment_entry_t **out, size_t cap, size_t *total);
bool requests_comment_complete(const requests_comment_entry_t *c);
core_str_t requests_comment_text(const requests_comment_entry_t *c);
#endif
