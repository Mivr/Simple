#ifndef D1WIRE_H
#define D1WIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/reservations/resv/resv.h"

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
    D1_EVENTS_PAGE = 50,
    D1_SERIES_PAGE = 200,
    D1_RESV_PAGE = 25,
    D1_MISSING_PAGE = 128,
    D1_MISSING_DROP_MAX = 32,
    D1_PUSH_ROUNDS_MAX = 5,
    D1_BRANDS_MAX = CAL_BRANDS_CAP,
    D1_EXTRA_BRANDS_MAX = 8,
    D1_NAME_CHARS = 120,
    D1_PARSE_SCRATCH_BYTES = 8192,
    D1_PARSE_ARENA_BYTES = 16384,
    D1_PARSE_DEPTH = 8,
    D1_DEADLINE_READ_MS = 10000,
    D1_DEADLINE_WRITE_MS = 15000,
    D1_TOKEN_RAW_BYTES = 18,
    D1_TOKEN_TEXT_BYTES = 24,
    D1_KEY_TEXT_BYTES = 23,
    D1_UUID_TEXT_BYTES = 36
};

enum { D1_PAGE_GAPS_OK = 1, D1_PAGE_ISSUED_ANY = 2, D1_PAGE_EMPTY_OK = 4 };

enum {
    D1_DONE_NONE = 0,
    D1_DONE_ROWS = 1,
    D1_DONE_EMPTY_REFUSED = 2,
    D1_DONE_APPLIED = 3,
    D1_DONE_FAILED = 4,
    D1_DONE_NOT_APPLIED = 5,
    D1_DONE_UNSURE = 6
};

typedef struct {
    uint8_t after_row[16];
    uint8_t after_issued[16];
    uint16_t page;
    uint8_t flags;
    uint8_t reserved[21];
} d1_arg_page_t;

typedef struct {
    int64_t from_ms;
    uint8_t from_id[16];
    uint16_t page;
    uint8_t reserved[30];
} d1_arg_changed_t;

typedef struct {
    uint8_t after[16];
    uint8_t upto[16];
    uint16_t count;
    uint8_t from_lowest;
    uint8_t reserved[21];
} d1_arg_missing_t;

typedef struct {
    uint32_t change;
    uint8_t rounds;
    uint8_t kind;
    uint8_t fields;
    uint8_t texts;
    uint8_t resv[16];
    char table[RESV_TABLE_BYTES];
    uint64_t notes_hash;
    uint16_t arrival_min;
    uint8_t party;
    uint8_t reserved[5];
} d1_arg_change_t;

typedef struct {
    uint8_t verdict;
    uint8_t flags;
    uint16_t rows;
    uint16_t skipped;
    uint16_t reserved;
    uint8_t last_row[16];
    uint8_t last_issued[16];
    uint8_t reserved2[8];
} d1_done_page_t;

typedef struct {
    uint8_t verdict;
    uint8_t reserved;
    uint16_t rows;
    uint16_t skipped;
    uint16_t reserved2;
    int64_t last_ms;
    uint8_t last_id[16];
    uint8_t reserved3[16];
} d1_done_changed_t;

typedef struct {
    uint8_t verdict;
    uint8_t refused;
    uint16_t rows;
    uint16_t dropped;
    uint16_t reserved;
    uint8_t reserved2[40];
} d1_done_missing_t;

typedef struct {
    uint8_t verdict;
    uint8_t reserved[3];
    uint32_t change;
    uint8_t reserved2[40];
} d1_done_change_t;

_Static_assert(sizeof(d1_arg_page_t) == CLUB_NET_ARG_BYTES, "d1_arg_page_t fills the call argument");
_Static_assert(offsetof(d1_arg_page_t, page) == 32, "d1_arg_page_t has no implicit padding");
_Static_assert(offsetof(d1_arg_page_t, flags) == 34, "d1_arg_page_t has no implicit padding");
_Static_assert(sizeof(d1_arg_changed_t) == CLUB_NET_ARG_BYTES, "d1_arg_changed_t fills the call argument");
_Static_assert(offsetof(d1_arg_changed_t, from_id) == 8, "d1_arg_changed_t has no implicit padding");
_Static_assert(offsetof(d1_arg_changed_t, page) == 24, "d1_arg_changed_t has no implicit padding");
_Static_assert(sizeof(d1_arg_missing_t) == CLUB_NET_ARG_BYTES, "d1_arg_missing_t fills the call argument");
_Static_assert(offsetof(d1_arg_missing_t, count) == 32, "d1_arg_missing_t has no implicit padding");
_Static_assert(offsetof(d1_arg_missing_t, from_lowest) == 34, "d1_arg_missing_t has no implicit padding");
_Static_assert(sizeof(d1_arg_change_t) == CLUB_NET_ARG_BYTES, "d1_arg_change_t fills the call argument");
_Static_assert(offsetof(d1_arg_change_t, resv) == 8, "d1_arg_change_t has no implicit padding");
_Static_assert(offsetof(d1_arg_change_t, table) == 24, "d1_arg_change_t has no implicit padding");
_Static_assert(offsetof(d1_arg_change_t, notes_hash) == 40, "d1_arg_change_t has no implicit padding");
_Static_assert(offsetof(d1_arg_change_t, arrival_min) == 48, "d1_arg_change_t has no implicit padding");
_Static_assert(offsetof(d1_arg_change_t, party) == 50, "d1_arg_change_t has no implicit padding");
_Static_assert(sizeof(d1_done_page_t) == CLUB_NET_DONE_ARG_BYTES, "d1_done_page_t fills the done argument");
_Static_assert(offsetof(d1_done_page_t, last_row) == 8, "d1_done_page_t has no implicit padding");
_Static_assert(offsetof(d1_done_page_t, last_issued) == 24, "d1_done_page_t has no implicit padding");
_Static_assert(sizeof(d1_done_changed_t) == CLUB_NET_DONE_ARG_BYTES, "d1_done_changed_t fills the done argument");
_Static_assert(offsetof(d1_done_changed_t, last_ms) == 8, "d1_done_changed_t has no implicit padding");
_Static_assert(offsetof(d1_done_changed_t, last_id) == 16, "d1_done_changed_t has no implicit padding");
_Static_assert(sizeof(d1_done_missing_t) == CLUB_NET_DONE_ARG_BYTES, "d1_done_missing_t fills the done argument");
_Static_assert(offsetof(d1_done_missing_t, dropped) == 4, "d1_done_missing_t has no implicit padding");
_Static_assert(sizeof(d1_done_change_t) == CLUB_NET_DONE_ARG_BYTES, "d1_done_change_t fills the done argument");
_Static_assert(offsetof(d1_done_change_t, change) == 4, "d1_done_change_t has no implicit padding");

typedef struct {
    uint8_t outside[16];
    cal_brand_t brand;
} d1_brand_t;

typedef struct {
    d1_brand_t brand[D1_BRANDS_MAX];
    uint8_t n_brands;
    uint8_t reserved[7];
} d1wire_session_t;

_Static_assert(sizeof(d1_brand_t) == 88, "d1_brand_t has no implicit padding");
_Static_assert(sizeof(d1wire_session_t) == 712, "the adapter session is 712 bytes");

bool d1wire_build(void *session, const club_config_t *config, const club_slices_t *slices,
                  const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request);

club_net_outcome_t d1wire_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                                core_arena_t *arena, const club_commands_t *out,
                                uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]);

bool d1wire_change_arg(const resv_outbound_t *change, uint8_t rounds, d1_arg_change_t *out);

uint64_t d1wire_notes_hash(core_str_t notes);

bool d1wire_time_ms(core_str_t text, int64_t *ms);

bool d1wire_key_ms(core_str_t text, int64_t *ms);

size_t d1wire_key_text(int64_t ms, char out[D1_KEY_TEXT_BYTES]);

bool d1wire_arrival(core_str_t text, uint16_t *minutes);

size_t d1wire_slug(core_str_t name, int32_t local_day, char out[CAL_TEXT]);

bool d1wire_manage_token(core_str_t key_hex, const uint8_t id[16], char out[D1_TOKEN_TEXT_BYTES]);

size_t d1wire_normalized_email(core_str_t email, char *out, size_t cap);

uint8_t d1wire_error_verdict(core_str_t message, int64_t code, uint16_t http_status, uint8_t kind,
                             char reason[RESV_REASON_BYTES]);
#endif
