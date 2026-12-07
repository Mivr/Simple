#ifndef SYSTEMS_OUTSIDE_D1_CATALOG_D1_CATALOG_H
#define SYSTEMS_OUTSIDE_D1_CATALOG_D1_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    D1_SCOPE = 2,
    D1_STARTED = D1_SCOPE * EV_SCOPE_KINDS + 0,
    D1_ENDED = D1_SCOPE * EV_SCOPE_KINDS + 1,
    D1_PARSE_NEXT = D1_SCOPE * EV_SCOPE_KINDS + 2,
    D1_PULL_AGAIN = D1_SCOPE * EV_SCOPE_KINDS + 3,
    D1_UNSURE = D1_SCOPE * EV_SCOPE_KINDS + 4,
    D1_CLOCK_TICK = D1_SCOPE * EV_SCOPE_KINDS + 5,
    D1_IO_BLOB_STORED = D1_SCOPE * EV_SCOPE_KINDS + 6,
    D1_OUTCALL_WANT = D1_SCOPE * EV_SCOPE_KINDS + 7,
    D1_OUTCALL_GO = D1_SCOPE * EV_SCOPE_KINDS + 8,
    D1_OUTCALL_RESULT = D1_SCOPE * EV_SCOPE_KINDS + 9,
    D1_OUTCALL_DONE = D1_SCOPE * EV_SCOPE_KINDS + 10,
    D1_OUTCALL_REQUEST = D1_SCOPE * EV_SCOPE_KINDS + 11,
    D1_OUTCALL_ANSWERED = D1_SCOPE * EV_SCOPE_KINDS + 12,
    D1_PARSE_SLICE = D1_SCOPE * EV_SCOPE_KINDS + 13,
    D1_CLOCK_WAKE = D1_SCOPE * EV_SCOPE_KINDS + 14,
    D1_BRANDS_SET = D1_SCOPE * EV_SCOPE_KINDS + 15
};

enum { D1_ENTRY_COUNT = 16, D1_OWN_COUNT = 5, D1_LIBRARY_COUNT = 3, D1_APPENDED_COUNT = 3 };

enum {
    D1_ARG_BYTES = OUTCALL_ARG_BYTES,
    D1_DONE_BYTES = OUTCALL_DONE_ARG_BYTES,
    D1_HASH_BYTES = OUTCALL_HASH_BYTES,
    D1_STARTED_BYTES = 64,
    D1_ENDED_BYTES = 64,
    D1_PARSE_NEXT_BYTES = 160,
    D1_PULL_AGAIN_BYTES = 64,
    D1_UNSURE_BYTES = 8,
    D1_PARSE_SLICE_BYTES = 56,
    D1_BRANDS_SET_BYTES = 8,
    D1_BRAND_ROW_BYTES = 96
};

enum {
    D1_OP_RESV_CHANGED = 1,
    D1_OP_RESV_ALL = 2,
    D1_OP_RESV_MISSING = 3,
    D1_OP_EVENTS = 4,
    D1_OP_SERIES = 5,
    D1_OP_CHECK = 6,
    D1_OP_PUSH = 7
};

enum {
    D1_DONE_NONE = 0,
    D1_DONE_ROWS = 1,
    D1_DONE_EMPTY_REFUSED = 2,
    D1_DONE_APPLIED = 3,
    D1_DONE_FAILED = 4,
    D1_DONE_NOT_APPLIED = 5,
    D1_DONE_UNSURE = 6
};

enum { D1_PAGE_GAPS_OK = 1, D1_PAGE_ISSUED_ANY = 2, D1_PAGE_EMPTY_OK = 4 };

enum { D1_WALK_PHASE_MAX = 7, D1_WALK_BYTES_MAX = OUTCALL_ANSWER_MAX };

enum {
    D1_ID_BYTES = 16,
    D1_TABLE_BYTES = 16,
    D1_ARG_PAGE_RESERVED_BYTES = 21,
    D1_ARG_CHANGED_RESERVED_BYTES = 30,
    D1_ARG_MISSING_RESERVED_BYTES = 21,
    D1_ARG_CHANGE_RESERVED_BYTES = 5,
    D1_DONE_PAGE_RESERVED_BYTES = 8,
    D1_DONE_CHANGED_RESERVED_BYTES = 16,
    D1_DONE_MISSING_RESERVED_BYTES = 40,
    D1_DONE_CHANGE_RESERVED_BYTES = 3,
    D1_DONE_CHANGE_TAIL_BYTES = 40,
    D1_PULL_AGAIN_RESERVED_BYTES = 6,
    D1_PARSE_SLICE_RESERVED_BYTES = 7,
    D1_BRANDS_SET_RESERVED_BYTES = 7,
    D1_BRAND_ROW_RESERVED_BYTES = 5,
    D1_BRAND_ROW_TAIL_BYTES = 4,
    D1_BRANDS_MAX = 8,
    D1_BRAND_NAME_MAX = 28,
    D1_BRAND_URL_MAX = 40,
    D1_BRANDS_TAIL_MAX = D1_BRANDS_MAX * D1_BRAND_ROW_BYTES
};

typedef struct d1_arg_page {
    uint8_t after_row[D1_ID_BYTES];
    uint8_t after_issued[D1_ID_BYTES];
    uint16_t page;
    uint8_t flags;
    uint8_t reserved[D1_ARG_PAGE_RESERVED_BYTES];
} d1_arg_page;

typedef struct d1_arg_changed {
    int64_t from_ms;
    uint8_t from_id[D1_ID_BYTES];
    uint16_t page;
    uint8_t reserved[D1_ARG_CHANGED_RESERVED_BYTES];
} d1_arg_changed;

typedef struct d1_arg_missing {
    uint8_t after[D1_ID_BYTES];
    uint8_t upto[D1_ID_BYTES];
    uint16_t count;
    uint8_t from_lowest;
    uint8_t reserved[D1_ARG_MISSING_RESERVED_BYTES];
} d1_arg_missing;

typedef struct d1_arg_change {
    uint32_t change;
    uint8_t rounds;
    uint8_t kind;
    uint8_t fields;
    uint8_t texts;
    uint8_t resv[D1_ID_BYTES];
    char table[D1_TABLE_BYTES];
    uint64_t notes_hash;
    uint16_t arrival_min;
    uint8_t party;
    uint8_t reserved[D1_ARG_CHANGE_RESERVED_BYTES];
} d1_arg_change;

typedef struct d1_done_page {
    uint8_t verdict;
    uint8_t flags;
    uint16_t rows;
    uint16_t skipped;
    uint16_t reserved;
    uint8_t last_row[D1_ID_BYTES];
    uint8_t last_issued[D1_ID_BYTES];
    uint8_t reserved_tail[D1_DONE_PAGE_RESERVED_BYTES];
} d1_done_page;

typedef struct d1_done_changed {
    uint8_t verdict;
    uint8_t reserved;
    uint16_t rows;
    uint16_t skipped;
    uint16_t reserved_gap;
    int64_t last_ms;
    uint8_t last_id[D1_ID_BYTES];
    uint8_t reserved_tail[D1_DONE_CHANGED_RESERVED_BYTES];
} d1_done_changed;

typedef struct d1_done_missing {
    uint8_t verdict;
    uint8_t refused;
    uint16_t rows;
    uint16_t dropped;
    uint16_t reserved;
    uint8_t reserved_tail[D1_DONE_MISSING_RESERVED_BYTES];
} d1_done_missing;

typedef struct d1_done_change {
    uint8_t verdict;
    uint8_t reserved[D1_DONE_CHANGE_RESERVED_BYTES];
    uint32_t change;
    uint8_t reserved_tail[D1_DONE_CHANGE_TAIL_BYTES];
} d1_done_change;

typedef struct d1_started {
    uint32_t call;
    uint16_t operation;
    uint16_t reserved;
    uint8_t arg[D1_ARG_BYTES];
} d1_started;

typedef struct d1_ended {
    uint32_t call;
    uint16_t operation;
    uint8_t reserved;
    uint8_t outcome;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint32_t commands;
    uint8_t done[D1_DONE_BYTES];
} d1_ended;

typedef struct d1_parse_next {
    uint64_t go_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t phase;
    uint8_t reserved;
    uint32_t offset;
    uint32_t rows;
    uint8_t hash[D1_HASH_BYTES];
    uint8_t arg[D1_ARG_BYTES];
    uint8_t done[D1_DONE_BYTES];
} d1_parse_next;

typedef struct d1_pull_again {
    uint16_t operation;
    uint8_t reserved[D1_PULL_AGAIN_RESERVED_BYTES];
    uint8_t arg[D1_ARG_BYTES];
} d1_pull_again;

typedef struct d1_unsure {
    uint32_t change;
    uint32_t reserved;
} d1_unsure;

typedef struct d1_parse_slice {
    uint64_t go_seq;
    uint8_t hash[D1_HASH_BYTES];
    uint32_t offset;
    uint32_t rows;
    uint8_t phase;
    uint8_t reserved[D1_PARSE_SLICE_RESERVED_BYTES];
} d1_parse_slice;

typedef struct d1_brands_set {
    uint8_t count;
    uint8_t reserved[D1_BRANDS_SET_RESERVED_BYTES];
} d1_brands_set;

typedef struct d1_brand_row {
    uint8_t outside[D1_ID_BYTES];
    uint8_t brand;
    uint8_t name_bytes;
    uint8_t url_bytes;
    uint8_t reserved[D1_BRAND_ROW_RESERVED_BYTES];
    char name[D1_BRAND_NAME_MAX];
    char url[D1_BRAND_URL_MAX];
    uint8_t reserved_tail[D1_BRAND_ROW_TAIL_BYTES];
} d1_brand_row;

_Static_assert(sizeof(d1_arg_page) == D1_ARG_BYTES, "d1_arg_page is 56 bytes");
_Static_assert(offsetof(d1_arg_page, after_issued) == 16, "d1_arg_page.after_issued is at 16");
_Static_assert(offsetof(d1_arg_page, page) == 32, "d1_arg_page.page is at 32");
_Static_assert(offsetof(d1_arg_page, flags) == 34, "d1_arg_page.flags is at 34");
_Static_assert(offsetof(d1_arg_page, reserved) == 35, "d1_arg_page.reserved is at 35");
_Static_assert(sizeof(d1_arg_changed) == D1_ARG_BYTES, "d1_arg_changed is 56 bytes");
_Static_assert(offsetof(d1_arg_changed, from_id) == 8, "d1_arg_changed.from_id is at 8");
_Static_assert(offsetof(d1_arg_changed, page) == 24, "d1_arg_changed.page is at 24");
_Static_assert(offsetof(d1_arg_changed, reserved) == 26, "d1_arg_changed.reserved is at 26");
_Static_assert(sizeof(d1_arg_missing) == D1_ARG_BYTES, "d1_arg_missing is 56 bytes");
_Static_assert(offsetof(d1_arg_missing, upto) == 16, "d1_arg_missing.upto is at 16");
_Static_assert(offsetof(d1_arg_missing, count) == 32, "d1_arg_missing.count is at 32");
_Static_assert(offsetof(d1_arg_missing, from_lowest) == 34, "d1_arg_missing.from_lowest is at 34");
_Static_assert(offsetof(d1_arg_missing, reserved) == 35, "d1_arg_missing.reserved is at 35");
_Static_assert(sizeof(d1_arg_change) == D1_ARG_BYTES, "d1_arg_change is 56 bytes");
_Static_assert(offsetof(d1_arg_change, rounds) == 4, "d1_arg_change.rounds is at 4");
_Static_assert(offsetof(d1_arg_change, resv) == 8, "d1_arg_change.resv is at 8");
_Static_assert(offsetof(d1_arg_change, table) == 24, "d1_arg_change.table is at 24");
_Static_assert(offsetof(d1_arg_change, notes_hash) == 40, "d1_arg_change.notes_hash is at 40");
_Static_assert(offsetof(d1_arg_change, arrival_min) == 48, "d1_arg_change.arrival_min is at 48");
_Static_assert(offsetof(d1_arg_change, party) == 50, "d1_arg_change.party is at 50");
_Static_assert(offsetof(d1_arg_change, reserved) == 51, "d1_arg_change.reserved is at 51");
_Static_assert(sizeof(d1_done_page) == D1_DONE_BYTES, "d1_done_page is 48 bytes");
_Static_assert(offsetof(d1_done_page, last_row) == 8, "d1_done_page.last_row is at 8");
_Static_assert(offsetof(d1_done_page, last_issued) == 24, "d1_done_page.last_issued is at 24");
_Static_assert(offsetof(d1_done_page, reserved_tail) == 40, "d1_done_page.reserved_tail is at 40");
_Static_assert(sizeof(d1_done_changed) == D1_DONE_BYTES, "d1_done_changed is 48 bytes");
_Static_assert(offsetof(d1_done_changed, last_ms) == 8, "d1_done_changed.last_ms is at 8");
_Static_assert(offsetof(d1_done_changed, last_id) == 16, "d1_done_changed.last_id is at 16");
_Static_assert(offsetof(d1_done_changed, reserved_tail) == 32, "d1_done_changed.reserved_tail is at 32");
_Static_assert(sizeof(d1_done_missing) == D1_DONE_BYTES, "d1_done_missing is 48 bytes");
_Static_assert(offsetof(d1_done_missing, dropped) == 4, "d1_done_missing.dropped is at 4");
_Static_assert(offsetof(d1_done_missing, reserved_tail) == 8, "d1_done_missing.reserved_tail is at 8");
_Static_assert(sizeof(d1_done_change) == D1_DONE_BYTES, "d1_done_change is 48 bytes");
_Static_assert(offsetof(d1_done_change, change) == 4, "d1_done_change.change is at 4");
_Static_assert(offsetof(d1_done_change, reserved_tail) == 8, "d1_done_change.reserved_tail is at 8");
_Static_assert(sizeof(d1_started) == D1_STARTED_BYTES, "d1.started is 64 bytes");
_Static_assert(offsetof(d1_started, operation) == 4, "d1_started.operation is at 4");
_Static_assert(offsetof(d1_started, reserved) == 6, "d1_started.reserved is at 6");
_Static_assert(offsetof(d1_started, arg) == 8, "d1_started.arg is at 8");
_Static_assert(sizeof(d1_ended) == D1_ENDED_BYTES, "d1.ended is 64 bytes");
_Static_assert(offsetof(d1_ended, operation) == 4, "d1_ended.operation is at 4");
_Static_assert(offsetof(d1_ended, reserved) == 6, "d1_ended.reserved is at 6");
_Static_assert(offsetof(d1_ended, outcome) == 7, "d1_ended.outcome is at 7");
_Static_assert(offsetof(d1_ended, http_status) == 8, "d1_ended.http_status is at 8");
_Static_assert(offsetof(d1_ended, retry_after_s) == 10, "d1_ended.retry_after_s is at 10");
_Static_assert(offsetof(d1_ended, commands) == 12, "d1_ended.commands is at 12");
_Static_assert(offsetof(d1_ended, done) == 16, "d1_ended.done is at 16");
_Static_assert(sizeof(d1_parse_next) == D1_PARSE_NEXT_BYTES, "d1.parse_next is 160 bytes");
_Static_assert(offsetof(d1_parse_next, call) == 8, "d1_parse_next.call is at 8");
_Static_assert(offsetof(d1_parse_next, operation) == 12, "d1_parse_next.operation is at 12");
_Static_assert(offsetof(d1_parse_next, phase) == 14, "d1_parse_next.phase is at 14");
_Static_assert(offsetof(d1_parse_next, reserved) == 15, "d1_parse_next.reserved is at 15");
_Static_assert(offsetof(d1_parse_next, offset) == 16, "d1_parse_next.offset is at 16");
_Static_assert(offsetof(d1_parse_next, rows) == 20, "d1_parse_next.rows is at 20");
_Static_assert(offsetof(d1_parse_next, hash) == 24, "d1_parse_next.hash is at 24");
_Static_assert(offsetof(d1_parse_next, arg) == 56, "d1_parse_next.arg is at 56");
_Static_assert(offsetof(d1_parse_next, done) == 112, "d1_parse_next.done is at 112");
_Static_assert(sizeof(d1_pull_again) == D1_PULL_AGAIN_BYTES, "d1.pull_again is 64 bytes");
_Static_assert(offsetof(d1_pull_again, reserved) == 2, "d1_pull_again.reserved is at 2");
_Static_assert(offsetof(d1_pull_again, arg) == 8, "d1_pull_again.arg is at 8");
_Static_assert(sizeof(d1_unsure) == D1_UNSURE_BYTES, "d1.unsure is 8 bytes");
_Static_assert(offsetof(d1_unsure, reserved) == 4, "d1_unsure.reserved is at 4");
_Static_assert(sizeof(d1_parse_slice) == D1_PARSE_SLICE_BYTES, "d1.parse_slice is 56 bytes");
_Static_assert(offsetof(d1_parse_slice, hash) == 8, "d1_parse_slice.hash is at 8");
_Static_assert(offsetof(d1_parse_slice, offset) == 40, "d1_parse_slice.offset is at 40");
_Static_assert(offsetof(d1_parse_slice, rows) == 44, "d1_parse_slice.rows is at 44");
_Static_assert(offsetof(d1_parse_slice, phase) == 48, "d1_parse_slice.phase is at 48");
_Static_assert(offsetof(d1_parse_slice, reserved) == 49, "d1_parse_slice.reserved is at 49");
_Static_assert(sizeof(d1_brands_set) == D1_BRANDS_SET_BYTES, "d1.brands_set is 8 bytes before its records");
_Static_assert(sizeof(d1_brand_row) == D1_BRAND_ROW_BYTES, "a brand record is 96 bytes");
_Static_assert(offsetof(d1_brand_row, brand) == 16, "d1_brand_row.brand is at 16");
_Static_assert(offsetof(d1_brand_row, reserved) == 19, "d1_brand_row.reserved is at 19");
_Static_assert(offsetof(d1_brand_row, name) == 24, "d1_brand_row.name is at 24");
_Static_assert(offsetof(d1_brand_row, url) == 52, "d1_brand_row.url is at 52");
_Static_assert(offsetof(d1_brand_row, reserved_tail) == 92, "d1_brand_row.reserved_tail is at 92");

extern const ev_entry d1_started_entry;
extern const ev_entry d1_ended_entry;
extern const ev_entry d1_parse_next_entry;
extern const ev_entry d1_pull_again_entry;
extern const ev_entry d1_unsure_entry;
extern const ev_entry d1_parse_slice_entry;
extern const ev_entry d1_brands_set_entry;
extern const ev_catalog d1_catalog;

#endif
