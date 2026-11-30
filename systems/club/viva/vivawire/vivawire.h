#ifndef VIVAWIRE_H
#define VIVAWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/base/kit/kit.h"

enum {
    VIVA_WINDOW_LIMIT_S = 259200,
    VIVA_TERMINALS_MAX = 16,
    VIVA_MERCHANT_MAX_BYTES = 64,
    VIVA_KEY_MAX_BYTES = 128,
    VIVA_CLIENT_MAX_BYTES = 128,
    VIVA_TOKEN_MAX_BYTES = 4096,
    VIVA_TOKEN_MARGIN_S = 120,
    VIVA_TOKEN_LIFE_MIN_S = 300,
    VIVA_TOKEN_LIFE_MAX_S = 86400,
    VIVA_STRING_MAX_BYTES = 4096,
    VIVA_JSON_DEPTH = 16,
    VIVA_TXN_PAGE_ROWS = 500,
    VIVA_DEADLINE_MS = 15000,
    VIVA_DEFAULT_HISTORY_S = 604800,
    VIVA_CURRENCY_EUR = 978,
    VIVA_TYPE_VERSION = 1
};

enum { VIVA_STARTED = CLUB_BASE_VIVA + CLUB_SIGNALS_AT, VIVA_ENDED, VIVA_SYNC_REQUESTED };

typedef enum {
    VIVA_OP_NONE = 0,
    VIVA_OP_SALES = 1,
    VIVA_OP_WALLETS = 2,
    VIVA_OP_BENEFICIARIES = 3,
    VIVA_OP_ACCOUNT_TXNS = 4
} viva_op_t;

typedef enum {
    VIVA_ANSWER_NONE = 0,
    VIVA_ANSWER_DATA = 1,
    VIVA_ANSWER_TOKEN = 2,
    VIVA_ANSWER_END = 3,
    VIVA_ANSWER_API_ERROR = 4,
    VIVA_ANSWER_TOKEN_REFUSED = 5,
    VIVA_ANSWER_HTTP_ERROR = 6,
    VIVA_ANSWER_MALFORMED = 7
} viva_answer_t;

enum { VIVA_ARG_LAST_WINDOW = 1, VIVA_ARG_FIRST_WINDOW = 2 };

enum { VIVA_DONE_MARKED = 1, VIVA_DONE_STARTED_FROM_CONFIG = 2, VIVA_DONE_LIST_COMPLETE = 4 };

enum { VIVA_NOTE_NONE = 0, VIVA_NOTE_NOT_CONFIGURED = 1, VIVA_NOTE_ACCOUNT_OFF = 2, VIVA_NOTE_GIVEN_UP = 3 };

enum { VIVA_SENT_NONE = 0, VIVA_SENT_OP = 1, VIVA_SENT_TOKEN = 2 };

enum { VIVA_TOKEN_NONE = 0, VIVA_TOKEN_OPEN = 1 };

typedef struct {
    int64_t now_utc;
    int64_t from_utc;
    int64_t to_utc;
    int64_t mark_utc;
    int64_t pass_to_utc;
    uint64_t wallet;
    uint32_t page;
    uint32_t flags;
} viva_arg_t;

typedef struct {
    int64_t newest_utc;
    int64_t from_utc;
    int64_t to_utc;
    uint32_t rows;
    uint32_t put;
    uint32_t skipped;
    uint32_t error_code;
    uint8_t answer;
    uint8_t flags;
    uint8_t reserved[6];
} viva_done_t;

typedef struct {
    uint32_t call;
    uint16_t op;
    uint16_t reserved;
    viva_arg_t arg;
} viva_started_t;

typedef struct {
    uint32_t call;
    uint16_t op;
    uint8_t note;
    uint8_t outcome;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint32_t commands;
    int64_t now_utc;
    viva_done_t done;
} viva_ended_t;

typedef struct {
    uint8_t reserved[8];
} viva_sync_requested_t;

typedef struct {
    int64_t token_expires_utc;
    int64_t window_from_utc;
    int64_t window_to_utc;
    uint32_t terminals[VIVA_TERMINALS_MAX];
    uint16_t token_len;
    uint8_t n_terminals;
    uint8_t token_state;
    uint8_t sent;
    uint8_t reserved[3];
    char token[VIVA_TOKEN_MAX_BYTES];
} viva_session_t;

_Static_assert(sizeof(viva_arg_t) == CLUB_NET_ARG_BYTES, "viva_arg_t fills CLUB_NET_WANTED.arg");
_Static_assert(offsetof(viva_arg_t, pass_to_utc) == 32, "viva_arg_t has no implicit padding");
_Static_assert(offsetof(viva_arg_t, wallet) == 40, "viva_arg_t has no implicit padding");
_Static_assert(offsetof(viva_arg_t, page) == 48, "viva_arg_t has no implicit padding");
_Static_assert(offsetof(viva_arg_t, flags) == 52, "viva_arg_t has no implicit padding");
_Static_assert(sizeof(viva_done_t) == CLUB_NET_DONE_ARG_BYTES, "viva_done_t fills CLUB_NET_DONE.arg");
_Static_assert(offsetof(viva_done_t, rows) == 24, "viva_done_t has no implicit padding");
_Static_assert(offsetof(viva_done_t, answer) == 40, "viva_done_t has no implicit padding");
_Static_assert(sizeof(viva_started_t) == 64, "VIVA_STARTED payload is 64 bytes");
_Static_assert(offsetof(viva_started_t, arg) == 8, "viva_started_t has no implicit padding");
_Static_assert(sizeof(viva_ended_t) == 72, "VIVA_ENDED payload is 72 bytes");
_Static_assert(offsetof(viva_ended_t, now_utc) == 16, "viva_ended_t has no implicit padding");
_Static_assert(offsetof(viva_ended_t, done) == 24, "viva_ended_t has no implicit padding");
_Static_assert(offsetof(viva_ended_t, http_status) == offsetof(club_net_done_t, http_status),
               "viva_ended_t keeps the layout of club_net_done_t");
_Static_assert(offsetof(viva_ended_t, retry_after_s) == offsetof(club_net_done_t, retry_after_s),
               "viva_ended_t keeps retry_after_s where club_net_done_t has it");
_Static_assert(sizeof(viva_sync_requested_t) == 8, "VIVA_SYNC_REQUESTED payload is 8 bytes");
_Static_assert(offsetof(viva_session_t, terminals) == 24, "viva_session_t has no implicit padding");
_Static_assert(offsetof(viva_session_t, token_len) == 88, "viva_session_t has no implicit padding");
_Static_assert(offsetof(viva_session_t, token) == 96, "viva_session_t has no implicit padding");
_Static_assert(sizeof(viva_session_t) == 4192, "viva_session_t is 4192 bytes");

extern const ev_type_t viva_types[];
extern const size_t viva_n_types;
extern const char viva_host_classic[];
extern const char viva_host_accounts[];
extern const char viva_host_api[];

const ev_type_t *viva_type(uint16_t type_id);

bool viva_build(void *session, const club_config_t *config, const club_slices_t *slices,
                const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request);

club_net_outcome_t viva_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                              core_arena_t *arena, const club_commands_t *out,
                              uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]);

bool viva_basic_auth(core_str_t user, core_str_t password, char *out, size_t cap, size_t *len);
bool viva_terminals_parse(core_str_t text, uint32_t terminals[VIVA_TERMINALS_MAX], uint8_t *count);
bool viva_start_day(const club_config_t *config, int64_t now_utc, int32_t *day);
bool viva_cents(core_str_t number, int64_t *cents);
bool viva_time_utc(core_str_t text, int64_t *utc);
size_t viva_local_text(int64_t utc, char *out, size_t cap);
size_t viva_offset_text(int64_t utc, char *out, size_t cap);
uint8_t viva_status_code(core_str_t status_id);
size_t viva_cut_text(core_str_t text, size_t cap);
#endif
