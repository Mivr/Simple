#ifndef SYSTEMS_OUTSIDE_VIVA_CATALOG_VIVA_CATALOG_H
#define SYSTEMS_OUTSIDE_VIVA_CATALOG_VIVA_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    VIVA_SCOPE = 3,
    VIVA_STARTED = VIVA_SCOPE * EV_SCOPE_KINDS + 0,
    VIVA_ENDED = VIVA_SCOPE * EV_SCOPE_KINDS + 1,
    VIVA_PARSE_NEXT = VIVA_SCOPE * EV_SCOPE_KINDS + 2,
    VIVA_PULL_AGAIN = VIVA_SCOPE * EV_SCOPE_KINDS + 3,
    VIVA_UNSURE = VIVA_SCOPE * EV_SCOPE_KINDS + 4,
    VIVA_RAISE_REFUSED = VIVA_SCOPE * EV_SCOPE_KINDS + 5,
    VIVA_CLOCK_TICK = VIVA_SCOPE * EV_SCOPE_KINDS + 6,
    VIVA_IO_BLOB_STORED = VIVA_SCOPE * EV_SCOPE_KINDS + 7,
    VIVA_OUTCALL_WANT = VIVA_SCOPE * EV_SCOPE_KINDS + 8,
    VIVA_OUTCALL_GO = VIVA_SCOPE * EV_SCOPE_KINDS + 9,
    VIVA_OUTCALL_RESULT = VIVA_SCOPE * EV_SCOPE_KINDS + 10,
    VIVA_OUTCALL_DONE = VIVA_SCOPE * EV_SCOPE_KINDS + 11,
    VIVA_OUTCALL_REQUEST = VIVA_SCOPE * EV_SCOPE_KINDS + 12,
    VIVA_OUTCALL_ANSWERED = VIVA_SCOPE * EV_SCOPE_KINDS + 13,
    VIVA_PARSE_SLICE = VIVA_SCOPE * EV_SCOPE_KINDS + 14,
    VIVA_CLOCK_WAKE = VIVA_SCOPE * EV_SCOPE_KINDS + 15,
    VIVA_CONFIG_SET = VIVA_SCOPE * EV_SCOPE_KINDS + 16,
    VIVA_ACCOUNT_SET = VIVA_SCOPE * EV_SCOPE_KINDS + 17
};

enum { VIVA_ENTRY_COUNT = 18, VIVA_OWN_COUNT = 6, VIVA_LIBRARY_COUNT = 3, VIVA_APPENDED_COUNT = 4 };

enum {
    VIVA_ARG_BYTES = OUTCALL_ARG_BYTES,
    VIVA_DONE_BYTES = OUTCALL_DONE_ARG_BYTES,
    VIVA_HASH_BYTES = OUTCALL_HASH_BYTES,
    VIVA_STARTED_BYTES = 64,
    VIVA_ENDED_BYTES = 64,
    VIVA_PARSE_NEXT_BYTES = 160,
    VIVA_PULL_AGAIN_BYTES = 64,
    VIVA_UNSURE_BYTES = 8,
    VIVA_RAISE_REFUSED_BYTES = 24,
    VIVA_PARSE_SLICE_BYTES = 56,
    VIVA_CONFIG_SET_BYTES = 72,
    VIVA_CONFIG_TERMINALS = 16,
    VIVA_CONFIG_RESERVED_BYTES = 2,
    VIVA_ACCOUNT_SET_BYTES = 8,
    VIVA_ACCOUNT_RESERVED_BYTES = 7
};

enum {
    VIVA_OP_NONE = 0,
    VIVA_OP_SALES = 1,
    VIVA_OP_WALLETS = 2,
    VIVA_OP_BENEFICIARIES = 3,
    VIVA_OP_ACCOUNT_TXNS = 4,
    VIVA_OP_TOKEN = 5
};

enum {
    VIVA_ANSWER_NONE = 0,
    VIVA_ANSWER_DATA = 1,
    VIVA_ANSWER_TOKEN = 2,
    VIVA_ANSWER_END = 3,
    VIVA_ANSWER_API_ERROR = 4,
    VIVA_ANSWER_TOKEN_REFUSED = 5,
    VIVA_ANSWER_HTTP_ERROR = 6,
    VIVA_ANSWER_MALFORMED = 7
};

enum { VIVA_ARG_LAST_WINDOW = 1, VIVA_ARG_FIRST_WINDOW = 2 };

enum { VIVA_DONE_MARKED = 1, VIVA_DONE_STARTED_FROM_CONFIG = 2, VIVA_DONE_LIST_COMPLETE = 4 };

enum { VIVA_NOTE_NONE = 0, VIVA_NOTE_NOT_CONFIGURED = 1, VIVA_NOTE_ACCOUNT_OFF = 2, VIVA_NOTE_GIVEN_UP = 3 };

enum { VIVA_WALK_PHASE_MAX = 7, VIVA_WALK_BYTES_MAX = OUTCALL_ANSWER_MAX };

enum {
    VIVA_SUBJECT_BYTES = 16,
    VIVA_NOTIFY_ADAPTER_FAILING = 0x0D01,
    VIVA_DONE_RESERVED_BYTES = 6,
    VIVA_PULL_AGAIN_RESERVED_BYTES = 6,
    VIVA_RAISE_REFUSED_RESERVED_BYTES = 6,
    VIVA_TOKEN_LIFE_MIN_S = 300,
    VIVA_TOKEN_LIFE_MAX_S = 86400,
    VIVA_DONE_TOKEN_GAP_BYTES = 32,
    VIVA_PARSE_SLICE_RESERVED_BYTES = 7
};

typedef struct viva_arg {
    int64_t now_utc;
    int64_t from_utc;
    int64_t to_utc;
    int64_t mark_utc;
    int64_t pass_to_utc;
    uint64_t wallet;
    uint32_t page;
    uint32_t flags;
} viva_arg;

typedef struct viva_done {
    int64_t newest_utc;
    int64_t from_utc;
    int64_t to_utc;
    uint32_t rows;
    uint32_t put;
    uint32_t skipped;
    uint32_t error_code;
    uint8_t answer;
    uint8_t flags;
    uint8_t reserved[VIVA_DONE_RESERVED_BYTES];
} viva_done;

typedef struct viva_done_token {
    uint32_t expires_in_s;
    uint8_t reserved_gap[VIVA_DONE_TOKEN_GAP_BYTES];
    uint32_t error_code;
    uint8_t answer;
    uint8_t flags;
    uint8_t reserved[VIVA_DONE_RESERVED_BYTES];
} viva_done_token;

typedef struct viva_started {
    uint32_t call;
    uint16_t operation;
    uint16_t reserved;
    uint8_t arg[VIVA_ARG_BYTES];
} viva_started;

typedef struct viva_ended {
    uint32_t call;
    uint16_t operation;
    uint8_t note;
    uint8_t outcome;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint32_t commands;
    uint8_t done[VIVA_DONE_BYTES];
} viva_ended;

typedef struct viva_parse_next {
    uint64_t go_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t phase;
    uint8_t reserved;
    uint32_t offset;
    uint32_t rows;
    uint8_t hash[VIVA_HASH_BYTES];
    uint8_t arg[VIVA_ARG_BYTES];
    uint8_t done[VIVA_DONE_BYTES];
} viva_parse_next;

typedef struct viva_pull_again {
    uint16_t operation;
    uint8_t reserved[VIVA_PULL_AGAIN_RESERVED_BYTES];
    uint8_t arg[VIVA_ARG_BYTES];
} viva_pull_again;

typedef struct viva_unsure {
    uint32_t call;
    uint16_t operation;
    uint16_t reserved;
} viva_unsure;

typedef struct viva_raise_refused {
    uint8_t subject[VIVA_SUBJECT_BYTES];
    uint16_t kind;
    uint8_t reserved[VIVA_RAISE_REFUSED_RESERVED_BYTES];
} viva_raise_refused;

typedef struct viva_parse_slice {
    uint64_t go_seq;
    uint8_t hash[VIVA_HASH_BYTES];
    uint32_t offset;
    uint32_t rows;
    uint8_t phase;
    uint8_t reserved[VIVA_PARSE_SLICE_RESERVED_BYTES];
} viva_parse_slice;

typedef struct viva_config_set {
    uint32_t terminals[VIVA_CONFIG_TERMINALS];
    int32_t start_day;
    uint8_t terminal_count;
    uint8_t start_set;
    uint8_t reserved[VIVA_CONFIG_RESERVED_BYTES];
} viva_config_set;

typedef struct viva_account_set {
    uint8_t keys;
    uint8_t reserved[VIVA_ACCOUNT_RESERVED_BYTES];
} viva_account_set;

_Static_assert(sizeof(viva_arg) == VIVA_ARG_BYTES, "viva_arg is 56 bytes");
_Static_assert(offsetof(viva_arg, pass_to_utc) == 32, "viva_arg.pass_to_utc is at 32");
_Static_assert(offsetof(viva_arg, wallet) == 40, "viva_arg.wallet is at 40");
_Static_assert(offsetof(viva_arg, page) == 48, "viva_arg.page is at 48");
_Static_assert(offsetof(viva_arg, flags) == 52, "viva_arg.flags is at 52");
_Static_assert(sizeof(viva_done) == VIVA_DONE_BYTES, "viva_done is 48 bytes");
_Static_assert(offsetof(viva_done, rows) == 24, "viva_done.rows is at 24");
_Static_assert(offsetof(viva_done, answer) == 40, "viva_done.answer is at 40");
_Static_assert(offsetof(viva_done, reserved) == 42, "viva_done.reserved is at 42");
_Static_assert(sizeof(viva_done_token) == VIVA_DONE_BYTES, "viva_done_token is 48 bytes");
_Static_assert(offsetof(viva_done_token, reserved_gap) == 4, "viva_done_token.reserved_gap is at 4");
_Static_assert(offsetof(viva_done_token, error_code) == offsetof(viva_done, error_code), "token error_code is at 36");
_Static_assert(offsetof(viva_done_token, answer) == offsetof(viva_done, answer), "token answer is at 40");
_Static_assert(offsetof(viva_done_token, reserved) == offsetof(viva_done, reserved), "token reserved is at 42");
_Static_assert(sizeof(viva_started) == VIVA_STARTED_BYTES, "viva.started is 64 bytes");
_Static_assert(offsetof(viva_started, operation) == 4, "viva_started.operation is at 4");
_Static_assert(offsetof(viva_started, reserved) == 6, "viva_started.reserved is at 6");
_Static_assert(offsetof(viva_started, arg) == 8, "viva_started.arg is at 8");
_Static_assert(sizeof(viva_ended) == VIVA_ENDED_BYTES, "viva.ended is 64 bytes");
_Static_assert(offsetof(viva_ended, operation) == 4, "viva_ended.operation is at 4");
_Static_assert(offsetof(viva_ended, note) == 6, "viva_ended.note is at 6");
_Static_assert(offsetof(viva_ended, outcome) == 7, "viva_ended.outcome is at 7");
_Static_assert(offsetof(viva_ended, http_status) == 8, "viva_ended.http_status is at 8");
_Static_assert(offsetof(viva_ended, retry_after_s) == 10, "viva_ended.retry_after_s is at 10");
_Static_assert(offsetof(viva_ended, commands) == 12, "viva_ended.commands is at 12");
_Static_assert(offsetof(viva_ended, done) == 16, "viva_ended.done is at 16");
_Static_assert(sizeof(viva_parse_next) == VIVA_PARSE_NEXT_BYTES, "viva.parse_next is 160 bytes");
_Static_assert(offsetof(viva_parse_next, call) == 8, "viva_parse_next.call is at 8");
_Static_assert(offsetof(viva_parse_next, operation) == 12, "viva_parse_next.operation is at 12");
_Static_assert(offsetof(viva_parse_next, phase) == 14, "viva_parse_next.phase is at 14");
_Static_assert(offsetof(viva_parse_next, reserved) == 15, "viva_parse_next.reserved is at 15");
_Static_assert(offsetof(viva_parse_next, offset) == 16, "viva_parse_next.offset is at 16");
_Static_assert(offsetof(viva_parse_next, rows) == 20, "viva_parse_next.rows is at 20");
_Static_assert(offsetof(viva_parse_next, hash) == 24, "viva_parse_next.hash is at 24");
_Static_assert(offsetof(viva_parse_next, arg) == 56, "viva_parse_next.arg is at 56");
_Static_assert(offsetof(viva_parse_next, done) == 112, "viva_parse_next.done is at 112");
_Static_assert(sizeof(viva_pull_again) == VIVA_PULL_AGAIN_BYTES, "viva.pull_again is 64 bytes");
_Static_assert(offsetof(viva_pull_again, reserved) == 2, "viva_pull_again.reserved is at 2");
_Static_assert(offsetof(viva_pull_again, arg) == 8, "viva_pull_again.arg is at 8");
_Static_assert(sizeof(viva_unsure) == VIVA_UNSURE_BYTES, "viva.unsure is 8 bytes");
_Static_assert(offsetof(viva_unsure, operation) == 4, "viva_unsure.operation is at 4");
_Static_assert(offsetof(viva_unsure, reserved) == 6, "viva_unsure.reserved is at 6");
_Static_assert(sizeof(viva_raise_refused) == VIVA_RAISE_REFUSED_BYTES, "viva.raise_refused is 24 bytes");
_Static_assert(offsetof(viva_raise_refused, kind) == 16, "viva_raise_refused.kind is at 16");
_Static_assert(offsetof(viva_raise_refused, reserved) == 18, "viva_raise_refused.reserved is at 18");
_Static_assert(sizeof(viva_parse_slice) == VIVA_PARSE_SLICE_BYTES, "viva.parse_slice is 56 bytes");
_Static_assert(offsetof(viva_parse_slice, hash) == 8, "viva_parse_slice.hash is at 8");
_Static_assert(offsetof(viva_parse_slice, offset) == 40, "viva_parse_slice.offset is at 40");
_Static_assert(offsetof(viva_parse_slice, rows) == 44, "viva_parse_slice.rows is at 44");
_Static_assert(offsetof(viva_parse_slice, phase) == 48, "viva_parse_slice.phase is at 48");
_Static_assert(offsetof(viva_parse_slice, reserved) == 49, "viva_parse_slice.reserved is at 49");
_Static_assert(sizeof(viva_config_set) == VIVA_CONFIG_SET_BYTES, "viva.config_set is 72 bytes");
_Static_assert(offsetof(viva_config_set, start_day) == 64, "viva_config_set.start_day is at 64");
_Static_assert(offsetof(viva_config_set, terminal_count) == 68, "viva_config_set.terminal_count is at 68");
_Static_assert(offsetof(viva_config_set, start_set) == 69, "viva_config_set.start_set is at 69");
_Static_assert(offsetof(viva_config_set, reserved) == 70, "viva_config_set.reserved is at 70");
_Static_assert(sizeof(viva_account_set) == VIVA_ACCOUNT_SET_BYTES, "viva.account_set is 8 bytes");
_Static_assert(offsetof(viva_account_set, reserved) == 1, "viva_account_set.reserved is at 1");

extern const ev_entry viva_started_entry;
extern const ev_entry viva_ended_entry;
extern const ev_entry viva_parse_next_entry;
extern const ev_entry viva_pull_again_entry;
extern const ev_entry viva_unsure_entry;
extern const ev_entry viva_raise_refused_entry;
extern const ev_entry viva_parse_slice_entry;
extern const ev_entry viva_config_set_entry;
extern const ev_entry viva_account_set_entry;
extern const ev_catalog viva_catalog;

bool viva_done_token_valid(const viva_done_token *done);

#endif
