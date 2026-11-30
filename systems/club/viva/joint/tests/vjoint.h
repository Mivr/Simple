#ifndef VJOINT_H
#define VJOINT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/viva/vivasync/vivasync.h"

enum {
    VJ_NOW = 1796904000,
    VJ_MINUTE = 60,
    VJ_HOUR = 3600,
    VJ_DAY = 86400,
    VJ_STEP = 2,
    VJ_FIRST_NIGHT_NOON = 1796292000,
    VJ_WEEK_NIGHTS = 7,
    VJ_SALES_CAP = 512,
    VJ_PAYEES_CAP = 16,
    VJ_WALLETS_CAP = 4,
    VJ_CALLS_CAP = 8192,
    VJ_QUEUE_CAP = 4,
    VJ_CHAIN_MAX = 4,
    VJ_LOCAL_TEXT = 19,
    VJ_UUID_TEXT = 36,
    VJ_IBAN_BYTES = 48,
    VJ_NAME_BYTES = 80,
    VJ_TILL = 16000001,
    VJ_TILL_TWO = 16000002,
    VJ_ONLINE = 16000099,
    VJ_FIRST_SALE = 70001,
    VJ_FIRST_PAYEE = 501,
    VJ_PRIMARY_WALLET = 4101,
    VJ_SECOND_WALLET = 4102,
    VJ_REFUSAL_CODE = 400,
    VJ_HTTP_OK = 200,
    VJ_HTTP_UNAUTHORIZED = 401,
    VJ_HTTP_NOT_FOUND = 404,
    VJ_HTTP_LIMITED = 429,
    VJ_HTTP_UNAVAILABLE = 503,
    VJ_FOREVER = 0x7FFFFFFF
};

typedef enum { VJ_FAULT_NONE = 0, VJ_FAULT_LIMITED, VJ_FAULT_API_ERROR, VJ_FAULT_DOWN } vj_fault_t;

typedef enum { VJ_PATH_OTHER = 0, VJ_PATH_SALES, VJ_PATH_WALLETS, VJ_PATH_PAYEES, VJ_PATH_COUNT } vj_path_t;

typedef struct {
    uint32_t number;
    uint32_t parent;
    int64_t ins_utc;
    int32_t amount_cents;
    int32_t tip_cents;
    int32_t commission_cents;
    uint32_t terminal;
    uint16_t currency;
    uint8_t type;
    char status;
} vj_sale_t;

typedef struct {
    uint32_t number;
    uint16_t currency;
    bool archived;
    bool removed;
    bool broken;
    char iban[VJ_IBAN_BYTES];
    char name[VJ_NAME_BYTES];
    char friendly[VJ_NAME_BYTES];
} vj_payee_t;

typedef struct {
    uint64_t wallet;
    int64_t amount_cents;
    int64_t available_cents;
    bool primary;
} vj_wallet_t;

typedef struct {
    vj_sale_t sales[VJ_SALES_CAP];
    size_t n_sales;
    vj_payee_t payees[VJ_PAYEES_CAP];
    size_t n_payees;
    vj_wallet_t wallets[VJ_WALLETS_CAP];
    size_t n_wallets;
    vj_fault_t fault;
    uint32_t fault_times;
    uint16_t retry_after_s;
    uint32_t served[VJ_PATH_COUNT];
    uint32_t bad_requests;
} vj_viva_t;

typedef struct {
    int64_t at_utc;
    int64_t from_utc;
    int64_t to_utc;
    uint16_t operation;
    uint16_t http_status;
    uint8_t path;
    uint8_t outcome;
    bool built;
} vj_call_t;

typedef struct {
    uint32_t builds;
    uint32_t refused_builds;
    uint32_t forbidden_requests;
    uint32_t commands;
    uint32_t failed_commands;
    uint32_t viva_facts;
    uint32_t rejections;
    uint32_t failed_runs;
    uint32_t second_wanted;
    uint32_t storms;
    uint32_t most_events;
    uint32_t opened;
    viva_ended_t last_ended;
} vj_stats_t;

typedef struct {
    uint16_t status;
    uint16_t retry_after_s;
    uint8_t path;
    size_t body_len;
    int64_t from_utc;
    int64_t to_utc;
} vj_answer_t;

extern vj_viva_t vj_viva;
extern vj_stats_t vj_stats;

bool vj_open(void);
bool vj_restart(void);
size_t vj_tick(int64_t now_utc);
size_t vj_ticks(int64_t from_utc, int64_t to_utc);
int64_t vj_last_tick(void);
void vj_sync_now(void);
hub_rc_t vj_command(uint16_t type, const void *payload, size_t bytes);
bool vj_quiet(void);
size_t vj_facts_of(uint16_t type);
size_t vj_fact_index(uint16_t type);
const viva_slice_t *vj_sync(void);
const cardpay_slice_t *vj_cardpay(void);
const wallet_slice_t *vj_wallet(void);
const notify_slice_t *vj_notify(void);
bool vj_cal_night(int64_t start_utc, int64_t end_utc);

const vj_call_t *vj_call(size_t index);
size_t vj_n_calls(void);
size_t vj_exchanges_between(vj_path_t path, int64_t from_utc, int64_t to_utc);
size_t vj_refused_between(uint16_t operation, int64_t from_utc, int64_t to_utc);
const vj_call_t *vj_last_exchange(vj_path_t path);

void vj_config_reset(void);
void vj_config_set(const char *key, const char *value);
core_str_t vj_config_get(void *ctx, core_str_t key);

vj_path_t vj_path_of(const club_request_t *request);
vj_answer_t vj_serve(const club_request_t *request, int64_t now_utc, char *body, size_t cap);
void vj_fault(vj_fault_t fault, uint32_t times, uint16_t retry_after_s);

bool vj_write_sales(core_buf_t *out, int64_t from_utc, int64_t to_utc, int64_t now_utc);
bool vj_write_wallets(core_buf_t *out);
bool vj_write_payees(core_buf_t *out);
bool vj_write_refusal(core_buf_t *out);

size_t vj_local_text(int64_t utc, char out[VJ_LOCAL_TEXT + 1]);
bool vj_local_utc(core_str_t text, int64_t *utc);
size_t vj_uuid_text(uint32_t number, char out[VJ_UUID_TEXT + 1]);
void vj_uuid_bytes(uint32_t number, uint8_t sale_id[CLUB_ID_BYTES]);
void vj_money_text(int64_t cents, char *out, size_t cap);

vj_sale_t *vj_add_sale(uint32_t number, int64_t ins_utc, int32_t amount_cents, uint32_t terminal);
vj_sale_t *vj_sale_of(uint32_t number);
void vj_seed_night(int32_t night, uint32_t first_number, size_t count);
void vj_seed_week(void);
void vj_seed_wallets(void);
vj_payee_t *vj_add_payee(uint32_t number, const char *iban, const char *name, const char *friendly);
vj_payee_t *vj_payee_of(uint32_t number);
void vj_seed_payees(void);

uint8_t vj_status_code(char status);
const cardpay_sale_t *vj_mirrored(uint32_t number);
size_t vj_sale_mismatches(int32_t first_night, int32_t last_night);
size_t vj_night_mismatches(int32_t first_night, int32_t last_night);
size_t vj_payee_mismatches(bool removed_known_gone);
const wallet_payee_t *vj_mirrored_payee(uint32_t number);
#endif
