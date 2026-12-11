#ifndef SYSTEMS_OUTSIDE_ICASH_CATALOG_ICASH_CATALOG_H
#define SYSTEMS_OUTSIDE_ICASH_CATALOG_ICASH_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    ICASH_SCOPE = 1,
    ICASH_STARTED = ICASH_SCOPE * EV_SCOPE_KINDS + 0,
    ICASH_ENDED = ICASH_SCOPE * EV_SCOPE_KINDS + 1,
    ICASH_PARSE_NEXT = ICASH_SCOPE * EV_SCOPE_KINDS + 2,
    ICASH_PULL_AGAIN = ICASH_SCOPE * EV_SCOPE_KINDS + 3,
    ICASH_UNSURE = ICASH_SCOPE * EV_SCOPE_KINDS + 4,
    ICASH_CLOCK_TICK = ICASH_SCOPE * EV_SCOPE_KINDS + 5,
    ICASH_IO_BLOB_STORED = ICASH_SCOPE * EV_SCOPE_KINDS + 6,
    ICASH_OUTCALL_WANT = ICASH_SCOPE * EV_SCOPE_KINDS + 7,
    ICASH_OUTCALL_GO = ICASH_SCOPE * EV_SCOPE_KINDS + 8,
    ICASH_OUTCALL_RESULT = ICASH_SCOPE * EV_SCOPE_KINDS + 9,
    ICASH_OUTCALL_DONE = ICASH_SCOPE * EV_SCOPE_KINDS + 10,
    ICASH_OUTCALL_REQUEST = ICASH_SCOPE * EV_SCOPE_KINDS + 11,
    ICASH_OUTCALL_ANSWERED = ICASH_SCOPE * EV_SCOPE_KINDS + 12,
    ICASH_LISTED = ICASH_SCOPE * EV_SCOPE_KINDS + 13,
    ICASH_QUEUED = ICASH_SCOPE * EV_SCOPE_KINDS + 14,
    ICASH_REFUSAL_TEXT = ICASH_SCOPE * EV_SCOPE_KINDS + 15,
    ICASH_PARSE_SLICE = ICASH_SCOPE * EV_SCOPE_KINDS + 16,
    ICASH_CLOCK_WAKE = ICASH_SCOPE * EV_SCOPE_KINDS + 17,
    ICASH_TILLS_SET = ICASH_SCOPE * EV_SCOPE_KINDS + 18
};

enum { ICASH_ENTRY_COUNT = 19, ICASH_OWN_COUNT = 5, ICASH_LIBRARY_COUNT = 3, ICASH_APPENDED_COUNT = 6 };

enum {
    ICASH_ARG_BYTES = OUTCALL_ARG_BYTES,
    ICASH_DONE_BYTES = OUTCALL_DONE_ARG_BYTES,
    ICASH_HASH_BYTES = OUTCALL_HASH_BYTES,
    ICASH_STARTED_BYTES = 64,
    ICASH_ENDED_BYTES = 64,
    ICASH_PARSE_NEXT_BYTES = 160,
    ICASH_PULL_AGAIN_BYTES = 64,
    ICASH_UNSURE_BYTES = 8,
    ICASH_LISTED_BYTES = 72,
    ICASH_QUEUED_BYTES = 72,
    ICASH_REFUSAL_TEXT_BYTES = 68,
    ICASH_PARSE_SLICE_BYTES = 56,
    ICASH_TILLS_SET_BYTES = 224
};

enum { ICASH_TILLS_IDS = 8, ICASH_TILLS_TIPS = 4, ICASH_TILLS_TIP_BYTES = 20, ICASH_TILLS_RESERVED_BYTES = 7 };

enum { ICASH_LISTED_IDS = 16, ICASH_REASON_BYTES = 64 };

enum { ICASH_LISTING_COMPLETED = 1, ICASH_LISTING_OPEN = 2 };

enum { ICASH_LISTED_END = 1, ICASH_LISTED_UNSORTED = 2, ICASH_LISTED_FLAGS_MAX = 3 };

enum {
    ICASH_OP_LOGIN = 0,
    ICASH_OP_ITEMS = 1,
    ICASH_OP_COMPLETED = 2,
    ICASH_OP_DELETED = 3,
    ICASH_OP_OPEN = 4,
    ICASH_OP_RECEIPT = 5,
    ICASH_OP_ADD = 6,
    ICASH_OP_UPDATE = 7,
    ICASH_OP_GROUPS = 8,
    ICASH_OP_GROUP_ADD = 9,
    ICASH_OP_GROUP_UPDATE = 10
};

enum {
    ICASH_NOTE_NONE = 0,
    ICASH_NOTE_STALE = 1,
    ICASH_NOTE_NOT_CONFIGURED = 2,
    ICASH_NOTE_GIVEN_UP = 3
};

enum {
    ICASH_ANSWER_NONE = 0,
    ICASH_ANSWER_DATA = 1,
    ICASH_ANSWER_CHANGE_DONE = 2,
    ICASH_ANSWER_CHANGE_REFUSED = 3,
    ICASH_ANSWER_LOGGED_IN = 4,
    ICASH_ANSWER_SESSION_LOST = 5,
    ICASH_ANSWER_SORT_REFUSED = 6,
    ICASH_ANSWER_ACCESS_DENIED = 7,
    ICASH_ANSWER_BAD_SIGNATURE = 8,
    ICASH_ANSWER_API_ERROR = 9,
    ICASH_ANSWER_MALFORMED = 10,
    ICASH_ANSWER_HTTP_ERROR = 11
};

enum { ICASH_ARG_SORT_OFF = 1, ICASH_ARG_UNSORTED = 2, ICASH_DONE_END = 1, ICASH_DONE_UNSORTED = 2, ICASH_DONE_LOGIN_ASKED = 4 };

enum { ICASH_WALK_PHASE_MAX = 7, ICASH_WALK_BYTES_MAX = OUTCALL_ANSWER_MAX };

enum { ICASH_ARG_RESERVED_BYTES = 3, ICASH_DONE_RESERVED_BYTES = 13 };

enum { ICASH_PULL_AGAIN_RESERVED_BYTES = 6, ICASH_PARSE_SLICE_RESERVED_BYTES = 7 };

typedef struct icash_arg {
    int64_t now_utc;
    int64_t from_utc;
    int64_t mark_utc;
    uint32_t offset;
    uint32_t prev_id;
    uint32_t count;
    uint32_t item_id;
    uint32_t rev;
    uint8_t flags;
    uint8_t reserved[ICASH_ARG_RESERVED_BYTES];
    uint32_t group;
    uint32_t reserved_tail;
} icash_arg;

typedef struct icash_done {
    int64_t newest_utc;
    uint32_t rows;
    uint32_t total;
    uint32_t last_id;
    uint32_t put;
    uint32_t skipped;
    uint32_t pos_id;
    uint8_t answer;
    uint8_t flags;
    uint8_t status;
    uint8_t reserved[ICASH_DONE_RESERVED_BYTES];
} icash_done;

typedef struct icash_started {
    uint32_t call;
    uint16_t operation;
    uint16_t reserved;
    uint8_t arg[ICASH_ARG_BYTES];
} icash_started;

typedef struct icash_ended {
    uint32_t call;
    uint16_t operation;
    uint8_t note;
    uint8_t outcome;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint32_t commands;
    uint8_t done[ICASH_DONE_BYTES];
} icash_ended;

typedef struct icash_parse_next {
    uint64_t go_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t phase;
    uint8_t reserved;
    uint32_t offset;
    uint32_t rows;
    uint8_t hash[ICASH_HASH_BYTES];
    uint8_t arg[ICASH_ARG_BYTES];
    uint8_t done[ICASH_DONE_BYTES];
} icash_parse_next;

typedef struct icash_pull_again {
    uint16_t operation;
    uint8_t reserved[ICASH_PULL_AGAIN_RESERVED_BYTES];
    uint8_t arg[ICASH_ARG_BYTES];
} icash_pull_again;

typedef struct icash_unsure {
    uint32_t change;
    uint16_t operation;
    uint16_t reserved;
} icash_unsure;

typedef struct icash_listed {
    uint8_t listing;
    uint8_t count;
    uint8_t flags;
    uint8_t reserved;
    uint32_t prev_id;
    uint32_t ids[ICASH_LISTED_IDS];
} icash_listed;

typedef struct icash_queued {
    uint8_t listing;
    uint8_t count;
    uint8_t overflow;
    uint8_t reserved;
    uint32_t reserved_tail;
    uint32_t ids[ICASH_LISTED_IDS];
} icash_queued;

typedef struct icash_refusal_text {
    uint32_t call;
    char reason[ICASH_REASON_BYTES];
} icash_refusal_text;

typedef struct icash_parse_slice {
    uint64_t go_seq;
    uint8_t hash[ICASH_HASH_BYTES];
    uint32_t offset;
    uint32_t rows;
    uint8_t phase;
    uint8_t reserved[ICASH_PARSE_SLICE_RESERVED_BYTES];
} icash_parse_slice;

typedef struct icash_tills_set {
    uint32_t door[ICASH_TILLS_IDS];
    uint32_t bar[ICASH_TILLS_IDS];
    uint32_t cash[ICASH_TILLS_IDS];
    uint32_t card[ICASH_TILLS_IDS];
    char tip[ICASH_TILLS_TIPS * ICASH_TILLS_TIP_BYTES];
    uint8_t tip_bytes[ICASH_TILLS_TIPS];
    uint8_t door_count;
    uint8_t bar_count;
    uint8_t cash_count;
    uint8_t card_count;
    uint8_t tip_count;
    uint8_t reserved[ICASH_TILLS_RESERVED_BYTES];
} icash_tills_set;

_Static_assert(sizeof(icash_arg) == ICASH_ARG_BYTES, "icash_arg is 56 bytes");
_Static_assert(offsetof(icash_arg, from_utc) == 8, "icash_arg.from_utc is at 8");
_Static_assert(offsetof(icash_arg, mark_utc) == 16, "icash_arg.mark_utc is at 16");
_Static_assert(offsetof(icash_arg, offset) == 24, "icash_arg.offset is at 24");
_Static_assert(offsetof(icash_arg, prev_id) == 28, "icash_arg.prev_id is at 28");
_Static_assert(offsetof(icash_arg, count) == 32, "icash_arg.count is at 32");
_Static_assert(offsetof(icash_arg, item_id) == 36, "icash_arg.item_id is at 36");
_Static_assert(offsetof(icash_arg, rev) == 40, "icash_arg.rev is at 40");
_Static_assert(offsetof(icash_arg, flags) == 44, "icash_arg.flags is at 44");
_Static_assert(offsetof(icash_arg, group) == 48, "icash_arg.group is at 48");
_Static_assert(offsetof(icash_arg, reserved_tail) == 52, "icash_arg.reserved_tail is at 52");
_Static_assert(sizeof(icash_done) == ICASH_DONE_BYTES, "icash_done is 48 bytes");
_Static_assert(offsetof(icash_done, rows) == 8, "icash_done.rows is at 8");
_Static_assert(offsetof(icash_done, total) == 12, "icash_done.total is at 12");
_Static_assert(offsetof(icash_done, last_id) == 16, "icash_done.last_id is at 16");
_Static_assert(offsetof(icash_done, put) == 20, "icash_done.put is at 20");
_Static_assert(offsetof(icash_done, skipped) == 24, "icash_done.skipped is at 24");
_Static_assert(offsetof(icash_done, pos_id) == 28, "icash_done.pos_id is at 28");
_Static_assert(offsetof(icash_done, answer) == 32, "icash_done.answer is at 32");
_Static_assert(offsetof(icash_done, flags) == 33, "icash_done.flags is at 33");
_Static_assert(offsetof(icash_done, status) == 34, "icash_done.status is at 34");
_Static_assert(offsetof(icash_done, reserved) == 35, "icash_done.reserved is at 35");
_Static_assert(sizeof(icash_started) == ICASH_STARTED_BYTES, "icash.started is 64 bytes");
_Static_assert(offsetof(icash_started, operation) == 4, "icash_started.operation is at 4");
_Static_assert(offsetof(icash_started, reserved) == 6, "icash_started.reserved is at 6");
_Static_assert(offsetof(icash_started, arg) == 8, "icash_started.arg is at 8");
_Static_assert(sizeof(icash_ended) == ICASH_ENDED_BYTES, "icash.ended is 64 bytes");
_Static_assert(offsetof(icash_ended, operation) == 4, "icash_ended.operation is at 4");
_Static_assert(offsetof(icash_ended, note) == 6, "icash_ended.note is at 6");
_Static_assert(offsetof(icash_ended, outcome) == 7, "icash_ended.outcome is at 7");
_Static_assert(offsetof(icash_ended, http_status) == 8, "icash_ended.http_status is at 8");
_Static_assert(offsetof(icash_ended, retry_after_s) == 10, "icash_ended.retry_after_s is at 10");
_Static_assert(offsetof(icash_ended, commands) == 12, "icash_ended.commands is at 12");
_Static_assert(offsetof(icash_ended, done) == 16, "icash_ended.done is at 16");
_Static_assert(sizeof(icash_parse_next) == ICASH_PARSE_NEXT_BYTES, "icash.parse_next is 160 bytes");
_Static_assert(offsetof(icash_parse_next, call) == 8, "icash_parse_next.call is at 8");
_Static_assert(offsetof(icash_parse_next, operation) == 12, "icash_parse_next.operation is at 12");
_Static_assert(offsetof(icash_parse_next, phase) == 14, "icash_parse_next.phase is at 14");
_Static_assert(offsetof(icash_parse_next, reserved) == 15, "icash_parse_next.reserved is at 15");
_Static_assert(offsetof(icash_parse_next, offset) == 16, "icash_parse_next.offset is at 16");
_Static_assert(offsetof(icash_parse_next, rows) == 20, "icash_parse_next.rows is at 20");
_Static_assert(offsetof(icash_parse_next, hash) == 24, "icash_parse_next.hash is at 24");
_Static_assert(offsetof(icash_parse_next, arg) == 56, "icash_parse_next.arg is at 56");
_Static_assert(offsetof(icash_parse_next, done) == 112, "icash_parse_next.done is at 112");
_Static_assert(sizeof(icash_pull_again) == ICASH_PULL_AGAIN_BYTES, "icash.pull_again is 64 bytes");
_Static_assert(offsetof(icash_pull_again, reserved) == 2, "icash_pull_again.reserved is at 2");
_Static_assert(offsetof(icash_pull_again, arg) == 8, "icash_pull_again.arg is at 8");
_Static_assert(sizeof(icash_unsure) == ICASH_UNSURE_BYTES, "icash.unsure is 8 bytes");
_Static_assert(offsetof(icash_unsure, operation) == 4, "icash_unsure.operation is at 4");
_Static_assert(offsetof(icash_unsure, reserved) == 6, "icash_unsure.reserved is at 6");
_Static_assert(sizeof(icash_listed) == ICASH_LISTED_BYTES, "icash.listed is 72 bytes");
_Static_assert(offsetof(icash_listed, count) == 1, "icash_listed.count is at 1");
_Static_assert(offsetof(icash_listed, flags) == 2, "icash_listed.flags is at 2");
_Static_assert(offsetof(icash_listed, reserved) == 3, "icash_listed.reserved is at 3");
_Static_assert(offsetof(icash_listed, prev_id) == 4, "icash_listed.prev_id is at 4");
_Static_assert(offsetof(icash_listed, ids) == 8, "icash_listed.ids is at 8");
_Static_assert(sizeof(icash_queued) == ICASH_QUEUED_BYTES, "icash.queued is 72 bytes");
_Static_assert(offsetof(icash_queued, count) == 1, "icash_queued.count is at 1");
_Static_assert(offsetof(icash_queued, overflow) == 2, "icash_queued.overflow is at 2");
_Static_assert(offsetof(icash_queued, reserved) == 3, "icash_queued.reserved is at 3");
_Static_assert(offsetof(icash_queued, reserved_tail) == 4, "icash_queued.reserved_tail is at 4");
_Static_assert(offsetof(icash_queued, ids) == 8, "icash_queued.ids is at 8");
_Static_assert(sizeof(icash_refusal_text) == ICASH_REFUSAL_TEXT_BYTES, "icash.refusal_text is 68 bytes");
_Static_assert(offsetof(icash_refusal_text, reason) == 4, "icash_refusal_text.reason is at 4");
_Static_assert(sizeof(icash_parse_slice) == ICASH_PARSE_SLICE_BYTES, "icash.parse_slice is 56 bytes");
_Static_assert(offsetof(icash_parse_slice, hash) == 8, "icash_parse_slice.hash is at 8");
_Static_assert(offsetof(icash_parse_slice, offset) == 40, "icash_parse_slice.offset is at 40");
_Static_assert(offsetof(icash_parse_slice, rows) == 44, "icash_parse_slice.rows is at 44");
_Static_assert(offsetof(icash_parse_slice, phase) == 48, "icash_parse_slice.phase is at 48");
_Static_assert(offsetof(icash_parse_slice, reserved) == 49, "icash_parse_slice.reserved is at 49");
_Static_assert(sizeof(icash_tills_set) == ICASH_TILLS_SET_BYTES, "icash.tills_set is 224 bytes");
_Static_assert(offsetof(icash_tills_set, tip) == 128, "icash_tills_set.tip is at 128");
_Static_assert(offsetof(icash_tills_set, tip_bytes) == 208, "icash_tills_set.tip_bytes is at 208");
_Static_assert(offsetof(icash_tills_set, door_count) == 212, "icash_tills_set.door_count is at 212");
_Static_assert(offsetof(icash_tills_set, tip_count) == 216, "icash_tills_set.tip_count is at 216");
_Static_assert(offsetof(icash_tills_set, reserved) == 217, "icash_tills_set.reserved is at 217");

extern const ev_entry icash_started_entry;
extern const ev_entry icash_ended_entry;
extern const ev_entry icash_parse_next_entry;
extern const ev_entry icash_pull_again_entry;
extern const ev_entry icash_unsure_entry;
extern const ev_entry icash_listed_entry;
extern const ev_entry icash_queued_entry;
extern const ev_entry icash_refusal_text_entry;
extern const ev_entry icash_parse_slice_entry;
extern const ev_entry icash_tills_set_entry;
extern const ev_catalog icash_catalog;

#endif
