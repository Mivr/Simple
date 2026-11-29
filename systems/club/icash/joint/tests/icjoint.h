#ifndef ICJOINT_H
#define ICJOINT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/icash/icashsync/icashsync.h"

enum {
    IJ_NOW = 1796540400,
    IJ_FIRST_DAY = 20791,
    IJ_DAY_S = 86400,
    IJ_ITEMS = 60,
    IJ_GROUPS = 8,
    IJ_RECEIPTS = 120,
    IJ_COMPLETE_RECEIPTS = 118,
    IJ_ITEMS_CAP = 80,
    IJ_RECEIPTS_CAP = 800,
    IJ_LINES_CAP = 3,
    IJ_PAYS_CAP = 2,
    IJ_NAME_BYTES = 64,
    IJ_INV_BYTES = 24,
    IJ_FIELDS_CAP = 24,
    IJ_VALUE_BYTES = 192,
    IJ_SES_BYTES = 24,
    IJ_FIRST_ITEM = 1001,
    IJ_FIRST_RECEIPT = 5001,
    IJ_VOID_RECEIPT = 5119,
    IJ_OPEN_RECEIPT = 5120,
    IJ_DOOR_REGISTER = 11,
    IJ_OTHER_REGISTER = 99,
    IJ_CASH_TYPE = 1,
    IJ_CARD_TYPE = 3,
    IJ_QUEUE_CAP = 4,
    IJ_CHAIN_MAX = 4,
    IJ_LOCAL_TEXT = 19,
    IJ_WEEK_FIRST_RECEIPT = 6001,
    IJ_WEEK_NIGHTS = 4,
    IJ_WEEK_VOIDS = 2,
    IJ_WEEK_NOW = IJ_NOW + 2 * IJ_DAY_S
};

typedef enum { IJ_CONFIG_FULL = 0, IJ_CONFIG_NO_KEY = 1 } ij_config_t;

typedef enum {
    IJ_M_UNKNOWN = 0,
    IJ_M_LOGIN,
    IJ_M_ITEMS,
    IJ_M_COMPLETED,
    IJ_M_DELETED,
    IJ_M_OPEN,
    IJ_M_RECEIPT,
    IJ_M_ADD,
    IJ_M_UPDATE,
    IJ_M_COUNT
} ij_method_t;

typedef enum { IJ_FAULT_NONE = 0, IJ_FAULT_LIMITED, IJ_FAULT_LOST, IJ_FAULT_EXPIRE, IJ_FAULT_REFUSE } ij_fault_t;

typedef enum { IJ_OP_NORMAL = 0, IJ_OP_OPEN = 1, IJ_OP_DELETED = 2 } ij_op_status_t;

typedef struct {
    uint32_t ident;
    uint8_t deleted;
    uint8_t forbid;
    uint8_t n_groups;
    bool removed;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[2];
    char inv[IJ_INV_BYTES];
    char name[IJ_NAME_BYTES];
} ij_item_t;

typedef struct {
    uint32_t ident;
    char name[IJ_NAME_BYTES];
} ij_group_t;

typedef struct {
    uint32_t pay_type;
    int32_t cents;
} ij_pay_t;

typedef struct {
    char inv[IJ_INV_BYTES];
    int64_t quantity5;
    int64_t price5;
    bool deleted;
} ij_line_t;

typedef struct {
    uint32_t ident;
    uint8_t status;
    bool refund;
    uint8_t n_pays;
    uint8_t n_lines;
    uint32_t register_id;
    int64_t create_utc;
    int64_t complete_utc;
    ij_pay_t pays[IJ_PAYS_CAP];
    ij_line_t lines[IJ_LINES_CAP];
} ij_receipt_t;

typedef struct {
    char name[IJ_NAME_BYTES];
    char value[IJ_VALUE_BYTES];
} ij_field_t;

typedef struct {
    ij_field_t fields[IJ_FIELDS_CAP];
    size_t n_fields;
} ij_form_t;

typedef struct {
    ij_item_t items[IJ_ITEMS_CAP];
    size_t n_items;
    ij_group_t groups[IJ_GROUPS + 2];
    size_t n_groups;
    ij_receipt_t receipts[IJ_RECEIPTS_CAP];
    size_t n_receipts;
    char ses[IJ_SES_BYTES];
    bool session_open;
    uint32_t logins;
    int64_t last_nonce;
    uint32_t next_item_id;
    uint32_t served[IJ_M_COUNT];
    uint32_t exchanges;
    uint32_t refusals;
    uint32_t writes;
    uint8_t fault;
    uint8_t fault_method;
    uint32_t fault_times;
    uint16_t retry_after_s;
} ij_pos_t;

typedef struct {
    uint32_t builds;
    uint32_t refused_builds;
    uint32_t commands;
    uint32_t failed_commands;
    uint32_t second_wanted;
    uint32_t icash_facts;
    uint32_t rejections;
    uint32_t failed_runs;
    uint32_t most_events;
    uint32_t storms;
    uint8_t last_outcome;
} ij_stats_t;

typedef struct {
    bool delivered;
    uint16_t status;
    uint16_t retry_after_s;
    size_t body_len;
} ij_answer_t;

extern ij_pos_t ij_pos;
extern ij_stats_t ij_stats;

bool ij_open(ij_config_t config);
bool ij_restart(void);
size_t ij_tick(int64_t now_utc);
size_t ij_ticks(int64_t from_utc, int64_t to_utc);
void ij_sync_now(void);
hub_rc_t ij_command(uint16_t type, const void *payload, size_t bytes);
size_t ij_facts(void);
size_t ij_facts_of(uint16_t type);
bool ij_quiet(void);
const icash_slice_t *ij_sync(void);
const pos_slice_t *ij_catalog(void);
const sales_slice_t *ij_sales(void);

core_str_t ij_config_get(void *ctx, core_str_t key);
core_str_t ij_config_value(core_str_t key);

void ij_seed(void);
void ij_seed_week(void);
ij_receipt_t *ij_add_receipt(uint32_t ident, uint8_t status, int64_t create_utc, int64_t complete_utc);
int64_t ij_night_end(int32_t night);
size_t ij_receipts_with(uint8_t status);
ij_item_t *ij_item_of(uint32_t ident);
ij_receipt_t *ij_receipt_of(uint32_t ident);
const char *ij_group_name(uint32_t group);
size_t ij_local_text(int64_t utc, char out[IJ_LOCAL_TEXT + 1]);
void ij_money_text(int64_t value, size_t decimals, char *out, size_t cap);

bool ij_form_read(core_str_t body, ij_form_t *form);
const char *ij_form_value(const ij_form_t *form, const char *name);
bool ij_form_number(const ij_form_t *form, const char *name, int64_t *value);
bool ij_form_signed(const ij_form_t *form);
bool ij_form_names(const ij_form_t *form, const char *const *names, size_t count);

ij_answer_t ij_serve(const club_request_t *request, char *body, size_t cap);
void ij_answer_error(core_buf_t *out, const char *message);
void ij_answer_data_open(json_writer_t *writer, core_buf_t *out);
bool ij_answer_data_close(json_writer_t *writer);
bool ij_serve_items(const ij_form_t *form, core_buf_t *out);
const char *ij_serve_add(const ij_form_t *form, core_buf_t *out);
const char *ij_serve_update(const ij_form_t *form, core_buf_t *out);
bool ij_serve_list(ij_method_t method, const ij_form_t *form, core_buf_t *out);
bool ij_serve_receipt(const ij_form_t *form, core_buf_t *out);

uint32_t ij_request_add(const char *name, int32_t price_cents, uint32_t group);
uint32_t ij_request_change(uint32_t pos_id, uint8_t mask, int32_t price_cents, uint8_t forbid, const char *name);
uint32_t ij_key_of(uint32_t pos_id);
bool ij_change_info(uint32_t change, pos_change_info_t *out);

size_t ij_item_mismatches(void);
size_t ij_items_not_on_pos(void);
size_t ij_receipt_mismatches(void);

#endif
