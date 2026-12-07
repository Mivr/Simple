#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_SRC_VIVA_PARSE_PART_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_SRC_VIVA_PARSE_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"

enum { VIVA_PARSE_STRING_BYTES = 4096, VIVA_PARSE_JSON_DEPTH = 16, VIVA_PARSE_IBAN_RAW_MAX = 64, VIVA_PARSE_ID_BYTES = 16 };

enum { VIVA_PARSE_TAKE_SKIP, VIVA_PARSE_TAKE_DONE, VIVA_PARSE_TAKE_FAIL };
enum { VIVA_PARSE_MEMBER_VALUE, VIVA_PARSE_MEMBER_END, VIVA_PARSE_MEMBER_BROKEN };

enum { VIVA_PARSE_SHAPE_NONE, VIVA_PARSE_SHAPE_OBJECT, VIVA_PARSE_SHAPE_ARRAY, VIVA_PARSE_SHAPE_OTHER };

enum { VIVA_PARSE_FLAG_MISSING, VIVA_PARSE_FLAG_TRUE, VIVA_PARSE_FLAG_FALSE, VIVA_PARSE_FLAG_BAD };

enum { VIVA_PARSE_ENDED, VIVA_PARSE_PAUSED, VIVA_PARSE_BROKEN, VIVA_PARSE_FAILED };

typedef struct viva_parse_reader {
    jpull_t pull;
    jpull_tok_t tok;
    int64_t shift;
    char text[VIVA_PARSE_STRING_BYTES];
} viva_parse_reader;

typedef struct viva_parse_survey {
    uint8_t shape;
    uint8_t success;
    uint8_t list;
    bool error_bad;
    uint32_t error_code;
    uint32_t count;
    uint32_t first_offset;
} viva_parse_survey;

typedef struct viva_parse_window {
    int64_t from_utc;
    int64_t to_utc;
    int64_t start_utc;
} viva_parse_window;

typedef struct viva_parse_sale_row {
    bank_cardpay_sale sale;
    int64_t amount;
    int64_t tip;
    int64_t commission;
    bool id_ok, time_ok, status_ok, type_ok, amount_ok, currency_ok, bad;
} viva_parse_sale_row;

typedef struct viva_parse_balance_row {
    bank_wallet_balance balance;
    bool wallet_ok, currency_ok, amount_ok, bad;
} viva_parse_balance_row;

typedef struct viva_parse_txn_row {
    bank_wallet_txn txn;
    char counter[BANK_TXN_TEXT_MAX];
    uint8_t counter_len;
    bool id_ok, created_ok, wallet_ok, type_ok, subtype_ok, amount_ok, bad;
} viva_parse_txn_row;

typedef struct viva_parse_payee {
    uint8_t account[VIVA_PARSE_ID_BYTES];
    char iban[BANK_IBAN_MAX];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t name_len, name_flags, friendly_len, friendly_flags;
    char name[BANK_NAME_MAX];
    char friendly[BANK_NAME_MAX];
} viva_parse_payee;

typedef struct viva_parse_payee_row {
    viva_parse_payee payee;
    bool account_ok, iban_ok, bad;
} viva_parse_payee_row;

typedef struct viva_parse_payees {
    viva_parse_payee list[VIVA_PARSE_PAYEES_MAX];
    uint32_t count;
} viva_parse_payees;

typedef struct viva_parse_walker viva_parse_walker;

typedef struct viva_parse_member {
    uint32_t seen;
    uint8_t key;
    jpull_kind_t kind;
    bool repeated;
} viva_parse_member;

typedef struct viva_parse_rows {
    const char *const *keys;
    uint8_t key_count;
    void (*row_start)(viva_parse_walker *walker);
    int (*field)(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind);
    void (*row_end)(viva_parse_walker *walker, bool repeated);
} viva_parse_rows;

struct viva_parse_walker {
    viva_parse_reader reader;
    viva_parse_survey survey;
    ev_out *out;
    const viva_parse_config *config;
    viva_arg arg;
    viva_done done;
    uint32_t pause_offset;
    uint32_t limit;
    bool failed;
    viva_parse_sale_row sale;
    viva_parse_balance_row balance;
    viva_parse_txn_row txn;
    viva_parse_payee_row payee;
    viva_parse_payees payees;
};

typedef struct viva_parse_job {
    uint64_t go_seq;
    uint32_t call, retry_after_s, first_row, offset;
    uint16_t operation, http_status;
    uint8_t exchanged, phase, slices;
    bool inline_body, first;
    const uint8_t *arg;
    const uint8_t *hash;
    viva_done done;
    core_str_t body;
} viva_parse_job;

_Static_assert(sizeof(viva_parse_walker) <= VIVA_PARSE_SCRATCH_BYTES, "the walker fits the scratch");

uint8_t viva_parse_phase_of(uint16_t operation);
const viva_parse_book *viva_parse_call_of(const viva_parse_walk *walk, uint64_t go_seq);
bool viva_parse_claims(const viva_parse_walk *walk, uint64_t go_seq);
bool viva_parse_slice_open(const viva_parse_walk *walk, const viva_parse_slice *event);

void viva_parse_give_up(const viva_parse_job *job, uint8_t outcome, ev_out *out);
void viva_parse_token(const viva_parse_job *job, const outcall_answered *event, ev_out *out);
void viva_parse_run(const viva_parse_job *job, const viva_parse_config *config, viva_parse_walker *walker, ev_out *out);
void viva_parse_result(const viva_parse_job *job, const viva_parse_walker *walker, uint8_t outcome, ev_out *out);
uint8_t viva_parse_status_verdict(uint16_t operation, uint16_t http_status, uint8_t *answer);
bool viva_parse_window_of(const viva_parse_config *config, uint16_t operation, const viva_arg *arg,
                          viva_parse_window *window);
uint8_t viva_parse_answer_verdict(viva_parse_walker *walker, uint16_t operation, core_str_t body);

bool viva_parse_survey_body(viva_parse_walker *walker, core_str_t body);
bool viva_parse_reader_open(viva_parse_reader *reader, core_str_t body, uint32_t offset);
jpull_kind_t viva_parse_next_token(viva_parse_reader *reader);
bool viva_parse_skip(viva_parse_reader *reader, jpull_kind_t first);
uint8_t viva_parse_key_index(const jpull_tok_t *tok, const char *const *keys, uint8_t key_count);
bool viva_parse_value_u64(const viva_parse_reader *reader, jpull_kind_t kind, uint64_t most, uint64_t *value);
bool viva_parse_value_cents(const viva_parse_reader *reader, jpull_kind_t kind, int64_t *cents);
bool viva_parse_value_string(const viva_parse_reader *reader, jpull_kind_t kind, core_str_t *text);
bool viva_parse_value_currency(const viva_parse_reader *reader, jpull_kind_t kind, uint16_t *currency);
uint32_t viva_parse_body_offset(const viva_parse_reader *reader);

int32_t viva_parse_member_next(viva_parse_walker *walker, const char *const *keys, uint8_t key_count,
                               viva_parse_member *member);
bool viva_parse_member_taken(viva_parse_walker *walker, const viva_parse_member *member, int32_t take);
bool viva_parse_object(viva_parse_walker *walker, const viva_parse_rows *rows, bool *repeated);
int viva_parse_rows_read(viva_parse_walker *walker, const viva_parse_rows *rows);
void viva_parse_count_row(viva_parse_walker *walker);
void viva_parse_count_skip(viva_parse_walker *walker);
void viva_parse_count_put(viva_parse_walker *walker, uint32_t puts);
bool viva_parse_emitted(viva_parse_walker *walker, bool emitted);

int viva_parse_sales(viva_parse_walker *walker, const viva_parse_job *job);
int viva_parse_wallets(viva_parse_walker *walker);
int viva_parse_txns(viva_parse_walker *walker);
int viva_parse_payees_slice(viva_parse_walker *walker, const viva_parse_job *job);

bool viva_parse_digits_u64(core_str_t text, uint64_t *value);
bool viva_parse_cents(core_str_t number, int64_t *cents);
bool viva_parse_time_utc(core_str_t text, int64_t *utc);
uint8_t viva_parse_status_code(core_str_t status_id);
size_t viva_parse_cut_text(core_str_t text, size_t cap);
size_t viva_parse_clean_copy(core_str_t text, char *out, size_t cap, bool *cut);
bool viva_parse_uuid(core_str_t text, uint8_t ident[VIVA_PARSE_ID_BYTES]);
bool viva_parse_account_id(core_str_t text, uint8_t account[VIVA_PARSE_ID_BYTES]);
bool viva_parse_iban_clean(core_str_t raw, char out[BANK_IBAN_MAX], uint8_t *length);

#endif
