#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_REQUESTS_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_REQUESTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

enum {
    REQUESTS_BODY_POOL_BYTES = 262144,
    REQUESTS_COMMENT_POOL_BYTES = 262144,
    REQUESTS_ENTRY_BYTES = 224,
    REQUESTS_COMMENT_ENTRY_BYTES = 24,
    REQUESTS_CHANGE_BYTES = 72,
    REQUESTS_BOOK_BYTES = 1146912,
    REQUESTS_OPEN_STATUSES = 0x1E,
    REQUESTS_ALL_STATUSES = 0x1FE
};

typedef struct requests_entry {
    int64_t created_utc;
    int64_t changed_utc;
    int64_t edited_utc;
    int64_t commented_utc;
    uint32_t author;
    uint32_t changed_by;
    uint32_t duplicate_of;
    uint32_t body_at;
    uint16_t n_comments;
    uint16_t title_len;
    uint16_t body_len;
    uint8_t kind;
    uint8_t status;
    uint8_t prev_status;
    uint8_t missing;
    uint8_t reserved[6];
    char title[FEEDBACK_TITLE_MAX];
} requests_entry;

typedef struct requests_comment_entry {
    int64_t created_utc;
    uint32_t request;
    uint32_t author;
    uint32_t text_at;
    uint16_t text_len;
    uint8_t missing;
    uint8_t reserved;
} requests_comment_entry;

typedef struct requests_change {
    int64_t time_utc;
    uint32_t request;
    uint32_t person;
    uint32_t duplicate_of;
    uint8_t status;
    uint8_t from_status;
    uint8_t note_len;
    uint8_t edits;
    char note[FEEDBACK_NOTE_MAX];
} requests_change;

typedef struct requests_book {
    requests_entry request[FEEDBACK_CAP];
    requests_comment_entry comment[FEEDBACK_COMMENTS_CAP];
    requests_change change[FEEDBACK_CHANGES_CAP];
    char body_pool[REQUESTS_BODY_POOL_BYTES];
    char comment_pool[REQUESTS_COMMENT_POOL_BYTES];
    uint32_t n_requests;
    uint32_t n_comments;
    uint32_t n_changes;
    uint32_t body_used;
    uint32_t comment_used;
    uint32_t n_rejected;
    uint32_t n_unapplied;
    uint32_t reserved;
} requests_book;

typedef struct requests_state {
    requests_book book;
} requests_state;

typedef struct requests_page {
    size_t skip;
    size_t room;
    size_t total;
} requests_page;

typedef struct requests_filter {
    uint32_t author;
    uint16_t statuses;
    uint8_t kind;
    uint8_t reserved;
} requests_filter;

_Static_assert(sizeof(requests_entry) == REQUESTS_ENTRY_BYTES, "a request entry is 224 bytes");
_Static_assert(offsetof(requests_entry, body_at) == 44, "requests_entry has no implicit padding");
_Static_assert(offsetof(requests_entry, title) == 64, "requests_entry has no implicit padding");
_Static_assert(sizeof(requests_comment_entry) == REQUESTS_COMMENT_ENTRY_BYTES, "a comment entry is 24 bytes");
_Static_assert(offsetof(requests_comment_entry, text_len) == 20, "requests_comment_entry has no implicit padding");
_Static_assert(sizeof(requests_change) == REQUESTS_CHANGE_BYTES, "a change entry is 72 bytes");
_Static_assert(offsetof(requests_change, note) == 24, "requests_change has no implicit padding");
_Static_assert(sizeof(requests_book) == REQUESTS_BOOK_BYTES, "the book is 1146912 bytes");
_Static_assert(sizeof(requests_state) == REQUESTS_BOOK_BYTES, "the module state is the book");
_Static_assert(sizeof(requests_filter) == 8, "requests_filter has no implicit padding");

extern const ev_module requests_module;

bool requests_is_open(uint8_t status);
uint32_t requests_count(const requests_book *book);
const requests_entry *requests_get(const requests_book *book, uint32_t request);
bool requests_title_complete(const requests_book *book, uint32_t request);
core_str_t requests_title(const requests_book *book, uint32_t request);
bool requests_body_complete(const requests_book *book, uint32_t request);
core_str_t requests_body(const requests_book *book, uint32_t request);
bool requests_comment_complete(const requests_comment_entry *comment);
core_str_t requests_comment_text(const requests_book *book, const requests_comment_entry *comment);
size_t requests_list(const requests_book *book, const requests_filter *filter, uint32_t *out, requests_page *page);
size_t requests_changes(const requests_book *book, uint32_t request, const requests_change **out, requests_page *page);
size_t requests_comments_of(const requests_book *book, uint32_t request, const requests_comment_entry **out,
                            requests_page *page);
bool requests_text_ok(core_str_t text, bool breaks_allowed);

#endif
