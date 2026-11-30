#ifndef ICASHWIRE_H
#define ICASHWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/pos/catalog/catalog.h"

enum {
    ICASH_PAGE_ROWS = 100,
    ICASH_LISTED_IDS = 16,
    ICASH_SES_BYTES = 64,
    ICASH_MAP_IDS = 8,
    ICASH_TIP_ITEMS = 4,
    ICASH_TIP_BYTES = 20,
    ICASH_KEY_MAX_BYTES = 128,
    ICASH_SECRET_MAX_BYTES = 128,
    ICASH_STRING_MAX_BYTES = 4096,
    ICASH_JSON_DEPTH = 16,
    ICASH_NONCE_BUMP_S = 3600,
    ICASH_DEADLINE_LIST_MS = 15000,
    ICASH_DEADLINE_MS = 10000,
    ICASH_DELETED_WINDOW_S = 86400,
    ICASH_DEFAULT_HISTORY_S = 604800,
    ICASH_GROUP_ID_MAX = 0x7FFFFFFF,
    ICASH_TYPE_VERSION = 1
};

enum {
    ICASH_LISTED = CLUB_BASE_ICASH + CLUB_COMMANDS_AT,
    ICASH_STARTED = CLUB_BASE_ICASH + CLUB_SIGNALS_AT,
    ICASH_ENDED,
    ICASH_QUEUED,
    ICASH_COUNTS,
    ICASH_SYNC_REQUESTED,
    ICASH_REJECTED
};

typedef enum {
    ICASH_OP_NONE = 0,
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
} icash_op_t;

typedef enum { ICASH_PASS_COMPLETED = 1, ICASH_PASS_OPEN = 2 } icash_pass_t;

typedef enum {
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
} icash_answer_t;

enum { ICASH_ARG_SORT_OFF = 1, ICASH_ARG_UNSORTED = 2 };

enum { ICASH_DONE_END = 1, ICASH_DONE_UNSORTED = 2 };

enum { ICASH_LISTED_END = 1, ICASH_LISTED_UNSORTED = 2 };

enum { ICASH_FETCHED_SKIPPED = 0 };

enum { ICASH_NOTE_NONE = 0, ICASH_NOTE_STALE = 1, ICASH_NOTE_NOT_CONFIGURED = 2, ICASH_NOTE_GIVEN_UP = 3 };

enum { ICASH_REJECT_BAD_COMMAND = 1 };

enum { ICASH_SESSION_NONE = 0, ICASH_SESSION_LOGIN_SENT = 1, ICASH_SESSION_OPEN = 2 };

typedef struct {
    int64_t now_utc;
    int64_t from_utc;
    int64_t mark_utc;
    uint32_t offset;
    uint32_t prev_id;
    uint32_t count;
    uint32_t id;
    uint32_t rev;
    uint8_t flags;
    uint8_t reserved[3];
    uint32_t group;
    uint32_t reserved2;
} icash_arg_t;

typedef struct {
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
    uint8_t reserved[13];
} icash_done_t;

typedef struct {
    uint8_t pass;
    uint8_t n;
    uint8_t flags;
    uint8_t reserved;
    uint32_t prev_id;
    uint32_t ids[ICASH_LISTED_IDS];
} icash_listed_t;

typedef struct {
    uint32_t call;
    uint16_t op;
    uint16_t reserved;
    icash_arg_t arg;
} icash_started_t;

typedef struct {
    uint32_t call;
    uint16_t op;
    uint8_t note;
    uint8_t outcome;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint32_t commands;
    int64_t now_utc;
    icash_done_t done;
} icash_ended_t;

typedef struct {
    uint8_t pass;
    uint8_t n;
    uint8_t overflow;
    uint8_t reserved;
    uint32_t reserved2;
    uint32_t ids[ICASH_LISTED_IDS];
} icash_queued_t;

typedef struct {
    uint32_t waiting;
    uint32_t failed;
} icash_counts_t;

typedef struct {
    uint8_t reserved[8];
} icash_sync_requested_t;

typedef struct {
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t reserved2;
} icash_rejected_t;

typedef struct {
    uint32_t door[ICASH_MAP_IDS];
    uint32_t bar[ICASH_MAP_IDS];
    uint32_t cash[ICASH_MAP_IDS];
    uint32_t card[ICASH_MAP_IDS];
    char tip[ICASH_TIP_ITEMS][ICASH_TIP_BYTES];
    uint8_t tip_len[ICASH_TIP_ITEMS];
    uint8_t n_door;
    uint8_t n_bar;
    uint8_t n_cash;
    uint8_t n_card;
    uint8_t n_tip;
    uint8_t reserved[7];
} icash_map_t;

typedef struct {
    int64_t last_nonce;
    uint8_t state;
    uint8_t ses_len;
    uint8_t reserved[6];
    char ses[ICASH_SES_BYTES];
    icash_map_t map;
} icash_session_t;

_Static_assert(sizeof(icash_arg_t) == CLUB_NET_ARG_BYTES, "icash_arg_t fills CLUB_NET_WANTED.arg");
_Static_assert(offsetof(icash_arg_t, offset) == 24, "icash_arg_t has no implicit padding");
_Static_assert(offsetof(icash_arg_t, flags) == 44, "icash_arg_t has no implicit padding");
_Static_assert(offsetof(icash_arg_t, group) == 48, "icash_arg_t has no implicit padding");
_Static_assert(sizeof(icash_done_t) == CLUB_NET_DONE_ARG_BYTES, "icash_done_t fills CLUB_NET_DONE.arg");
_Static_assert(offsetof(icash_done_t, answer) == 32, "icash_done_t has no implicit padding");
_Static_assert(sizeof(icash_listed_t) == 72, "ICASH_LISTED payload is 72 bytes");
_Static_assert(offsetof(icash_listed_t, ids) == 8, "icash_listed_t has no implicit padding");
_Static_assert(sizeof(icash_started_t) == 64, "ICASH_STARTED payload is 64 bytes");
_Static_assert(offsetof(icash_started_t, arg) == 8, "icash_started_t has no implicit padding");
_Static_assert(sizeof(icash_ended_t) == 72, "ICASH_ENDED payload is 72 bytes");
_Static_assert(offsetof(icash_ended_t, now_utc) == 16, "icash_ended_t has no implicit padding");
_Static_assert(offsetof(icash_ended_t, done) == 24, "icash_ended_t has no implicit padding");
_Static_assert(offsetof(icash_ended_t, http_status) == offsetof(club_net_done_t, http_status),
               "icash_ended_t keeps the layout of club_net_done_t");
_Static_assert(offsetof(icash_ended_t, retry_after_s) == offsetof(club_net_done_t, retry_after_s),
               "icash_ended_t keeps retry_after_s where club_net_done_t has it");
_Static_assert(sizeof(icash_queued_t) == 72, "ICASH_QUEUED payload is 72 bytes");
_Static_assert(offsetof(icash_queued_t, ids) == 8, "icash_queued_t has no implicit padding");
_Static_assert(sizeof(icash_counts_t) == 8, "ICASH_COUNTS payload is 8 bytes");
_Static_assert(sizeof(icash_sync_requested_t) == 8, "ICASH_SYNC_REQUESTED payload is 8 bytes");
_Static_assert(sizeof(icash_rejected_t) == 8, "ICASH_REJECTED payload is 8 bytes");
_Static_assert(sizeof(icash_map_t) == 224, "icash_map_t is 224 bytes");
_Static_assert(offsetof(icash_map_t, tip_len) == 208, "icash_map_t has no implicit padding");
_Static_assert(sizeof(icash_session_t) == 304, "icash_session_t is 304 bytes");
_Static_assert(offsetof(icash_session_t, map) == 80, "icash_session_t has no implicit padding");

extern const ev_type_t icash_types[];
extern const size_t icash_n_types;
extern const char icash_host[];

const ev_type_t *icash_type(uint16_t id);

bool icash_build(void *session, const club_config_t *config, const club_slices_t *slices,
                 const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request);

club_net_outcome_t icash_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                               core_arena_t *arena, const club_commands_t *out,
                               uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]);

bool icash_map_load(const club_config_t *config, icash_map_t *out);
bool icash_sign(core_str_t secret, int64_t nonce, core_str_t warehouse, core_str_t key, char hex[64]);
bool icash_cents(core_str_t decimal, int64_t *cents);
bool icash_local_utc(core_str_t text, int64_t *utc);
size_t icash_local_text(int64_t utc, char *out, size_t cap);
size_t icash_cut_text(core_str_t text, size_t cap);
#endif
