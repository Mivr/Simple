#ifndef SYSTEMS_CLUB_VIVA_VIVAWIRE_SRC_VIVAWIRE_INTERNAL_H
#define SYSTEMS_CLUB_VIVA_VIVAWIRE_SRC_VIVAWIRE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/club/viva/vivawire/vivawire.h"

enum {
    VIVA_LOCAL_TEXT_BYTES = 19,
    VIVA_OFFSET_TEXT_BYTES = 25,
    VIVA_START_WINDOW_S = 1800,
    VIVA_START_SECOND_OF_DAY = 43200,
    VIVA_AUTH_MAX_BYTES = 272,
    VIVA_IBAN_RAW_MAX = 64,
    VIVA_ROW_KEYS_MAX = 32,
    VIVA_OP_FIRST = VIVA_OP_SALES,
    VIVA_OP_LAST = VIVA_OP_ACCOUNT_TXNS
};

typedef enum { VIVA_TAKE_SKIP = 0, VIVA_TAKE_DONE = 1, VIVA_TAKE_FAIL = 2 } viva_take_t;

typedef enum { VIVA_SHAPE_NONE = 0, VIVA_SHAPE_OBJECT = 1, VIVA_SHAPE_ARRAY = 2, VIVA_SHAPE_OTHER = 3 } viva_shape_t;

typedef enum { VIVA_FLAG_MISSING = 0, VIVA_FLAG_TRUE = 1, VIVA_FLAG_FALSE = 2, VIVA_FLAG_BAD = 3 } viva_flag_t;

typedef struct {
    core_str_t merchant;
    core_str_t api_key;
    core_str_t client;
    core_str_t secret;
    uint32_t terminals[VIVA_TERMINALS_MAX];
    uint8_t n_terminals;
    bool account_on;
    int32_t start_day;
} viva_creds_t;

typedef struct {
    jpull_t pull;
    jpull_tok_t tok;
} viva_reader_t;

typedef struct {
    uint8_t shape;
    uint8_t success;
    uint8_t list;
    bool error_bad;
    bool expires_ok;
    uint32_t error_code;
    uint32_t expires_in;
    uint16_t token_len;
    char token[VIVA_TOKEN_MAX_BYTES];
} viva_survey_t;

typedef struct {
    viva_reader_t reader;
    viva_session_t *session;
    const club_commands_t *out;
    core_arena_t *arena;
    viva_arg_t arg;
    viva_done_t done;
    bool failed;
} viva_walk_t;

typedef struct {
    const char *const *keys;
    uint8_t n_keys;
    viva_take_t (*field)(viva_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind);
    void (*row_end)(viva_walk_t *walk, void *row, bool repeated);
    size_t row_bytes;
} viva_rows_t;

bool viva_creds_load(const club_config_t *config, int64_t now_utc, viva_creds_t *out);
bool viva_digits_u64(core_str_t text, uint64_t *value);
bool viva_text_is(core_str_t text, const char *literal);
size_t viva_clean_copy(core_str_t text, char *out, size_t cap, bool *cut);

bool viva_uuid(core_str_t text, uint8_t id[CLUB_ID_BYTES]);
bool viva_account_id(core_str_t text, uint8_t account[CLUB_ID_BYTES]);
bool viva_iban_ok(core_str_t iban);
bool viva_iban_clean(core_str_t raw, char out[WALLET_IBAN_MAX], uint8_t *len);

typedef struct {
    viva_arg_t arg;
    uint16_t op;
    bool token;
    int64_t from_utc;
    int64_t to_utc;
    core_str_t bearer;
} viva_plan_t;

bool viva_request_write(const viva_plan_t *plan, const viva_creds_t *creds, core_buf_t *scratch,
                        club_request_t *request);

bool viva_reader_open(viva_reader_t *reader, core_str_t body, char *scratch);
jpull_kind_t viva_reader_next(viva_reader_t *reader);
bool viva_reader_skip(viva_reader_t *reader, jpull_kind_t first);
uint8_t viva_key_index(const jpull_tok_t *tok, const char *const *keys, uint8_t n_keys);
bool viva_value_u64(const viva_reader_t *reader, jpull_kind_t kind, uint64_t max, uint64_t *value);
bool viva_value_cents(const viva_reader_t *reader, jpull_kind_t kind, int64_t *cents);
bool viva_value_string(const viva_reader_t *reader, jpull_kind_t kind, core_str_t *text);
bool viva_value_currency(const viva_reader_t *reader, jpull_kind_t kind, uint16_t *currency);

bool viva_survey(viva_reader_t *reader, core_str_t body, char *scratch, viva_survey_t *out);

void *viva_walk_alloc(viva_walk_t *walk, size_t bytes);
bool viva_walk_object(viva_walk_t *walk, void *row, const viva_rows_t *rows, bool *repeated);
bool viva_walk_array(viva_walk_t *walk, void *row, const viva_rows_t *rows);
bool viva_walk_to_key(viva_walk_t *walk, const char *key, jpull_kind_t *kind);
bool viva_issue(viva_walk_t *walk, uint16_t type, const void *payload, size_t bytes);
void viva_count_skip(viva_walk_t *walk);

bool viva_parse_sales(viva_walk_t *walk);
bool viva_parse_wallets(viva_walk_t *walk);
bool viva_parse_payees(viva_walk_t *walk);
bool viva_parse_txns(viva_walk_t *walk);

#endif
