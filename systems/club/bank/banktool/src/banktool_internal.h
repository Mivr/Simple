#ifndef BANKTOOL_SRC_INTERNAL_H
#define BANKTOOL_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/bank/banktool/banktool.h"
#include "systems/club/people/people/people.h"

enum {
    BANKTOOL_ARG_NAME_SHOWN = 64,
    BANKTOOL_CENTS_PER_EURO = 100,
    BANKTOOL_FIRST_DAY = 10957,
    BANKTOOL_LAST_DAY = 47481,
    BANKTOOL_CURRENCY_EUR = 978,
    BANKTOOL_PAYMENTS_OFFSET_MAX = 1024,
    BANKTOOL_REQUEST_EURO_MAX = 100000,
    BANKTOOL_ID_TEXT_BYTES = 40
};

typedef enum { BANKTOOL_ARG_ABSENT, BANKTOOL_ARG_GIVEN, BANKTOOL_ARG_BAD } banktool_arg_t;

typedef enum { BANKTOOL_ANSWERED, BANKTOOL_REFUSED, BANKTOOL_NO_FACT, BANKTOOL_NOT_RECORDED } banktool_outcome_t;

typedef struct {
    banktool_outcome_t outcome;
    uint8_t reason;
    size_t fact;
} banktool_result_t;

typedef struct {
    const char *one;
    const char *many;
} banktool_noun_t;

typedef struct {
    banktool_ctx_t *ctx;
    const cardpay_slice_t *cardpay;
    const wallet_slice_t *wallet;
    const payreq_slice_t *payreq;
    const payreq_texts_t *texts;
    const sales_slice_t *sales;
    const people_slice_t *people;
    const invoices_slice_t *invoices;
    const ledger_slice_t *ledger;
    int64_t now_utc;
    int32_t today;
    int32_t tonight;
} banktool_run_t;

typedef struct {
    payreq_request_t request;
    const wallet_payee_t *payee;
    size_t n_invoices;
} banktool_request_t;

typedef bool (*banktool_body_t)(banktool_run_t *run, const json_value_t *args, core_buf_t *text);

bool banktool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, banktool_body_t body);

void banktool_put(core_buf_t *text, const char *literal);
void banktool_put_str(core_buf_t *text, core_str_t value);
void banktool_put_u64(core_buf_t *text, uint64_t value);
void banktool_put_line(core_buf_t *text, const char *line);
bool banktool_fail(core_buf_t *text, const char *message);
void banktool_put_count(core_buf_t *text, uint64_t count, banktool_noun_t noun);
void banktool_put_amount(core_buf_t *text, int64_t cents);
void banktool_put_cents(core_buf_t *text, int64_t cents);
void banktool_put_signed_cents(core_buf_t *text, int64_t cents);
void banktool_put_date(core_buf_t *text, int64_t day);
void banktool_put_night(core_buf_t *text, int32_t night);
void banktool_put_weekday(core_buf_t *text, int32_t night, bool full_name);
void banktool_put_time(core_buf_t *text, int64_t utc);
void banktool_put_person(core_buf_t *text, const banktool_run_t *run, uint32_t person);
void banktool_put_arg_name(core_buf_t *text, core_str_t name);
void banktool_put_uuid(core_buf_t *text, const uint8_t uuid_bytes[CLUB_ID_BYTES]);
void banktool_put_account(core_buf_t *text, const uint8_t account[CLUB_ID_BYTES]);
void banktool_put_ids(core_buf_t *text, const uint32_t *ids, size_t count);
void banktool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset);
size_t banktool_limit(size_t start);

bool banktool_args_object(const json_value_t *args, core_buf_t *text);
bool banktool_args_known(const json_value_t *args, const char *const *names, size_t n_names, core_buf_t *text);
const json_value_t *banktool_arg(const json_value_t *args, const char *name);
bool banktool_required(banktool_arg_t got, const char *name, core_buf_t *text);
bool banktool_whole_number(const json_value_t *value, uint32_t max, uint32_t *out);
banktool_arg_t banktool_arg_date(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text);
bool banktool_arg_offset(const json_value_t *args, uint32_t max, uint32_t *offset, core_buf_t *text);
bool banktool_arg_flag(const json_value_t *args, const char *name, bool *flag, core_buf_t *text);
bool banktool_cents_from_number(core_str_t number, int64_t max_cents, int64_t *cents);
bool banktool_printable(core_str_t value);
bool banktool_arg_request(const banktool_run_t *run, const json_value_t *args, bool required, uint32_t *request,
                          core_buf_t *text);
bool banktool_due_window(int32_t day, int32_t today, core_buf_t *text);
bool banktool_paid_window(int32_t day, int32_t today, core_buf_t *text);

const ev_type_t *banktool_row(uint16_t type);
banktool_result_t banktool_submit(banktool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                  uint16_t expected);
bool banktool_send_reason(banktool_ctx_t *ctx, uint32_t request, core_str_t reason);

void banktool_put_payee(core_buf_t *text, const wallet_payee_t *payee);
void banktool_put_state(core_buf_t *text, const banktool_run_t *run, const payreq_record_t *record);
void banktool_put_request_line(core_buf_t *text, const banktool_run_t *run, const payreq_record_t *record);
void banktool_put_pay_block(core_buf_t *text, const banktool_run_t *run, core_str_t iban, int64_t cents,
                            core_str_t reason);
core_str_t banktool_record_iban(const payreq_record_t *record);

bool banktool_card_income(banktool_run_t *run, const json_value_t *args, core_buf_t *text);
void banktool_put_difference(core_buf_t *text, int64_t difference, bool sentence);
void banktool_write_night(banktool_run_t *run, int32_t night, uint32_t offset, core_buf_t *text);
void banktool_write_unmatched(banktool_run_t *run, uint32_t offset, size_t start, core_buf_t *text);
bool banktool_wallet(banktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool banktool_request_args(const banktool_run_t *run, const json_value_t *args, banktool_request_t *query,
                           core_buf_t *text);
bool banktool_request_payment(banktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool banktool_list_requests(banktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool banktool_mark_paid(banktool_run_t *run, const json_value_t *args, core_buf_t *text);
bool banktool_cancel_request(banktool_run_t *run, const json_value_t *args, core_buf_t *text);

bool banktool_get_card_income(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool banktool_get_wallet(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool banktool_request_payment_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool banktool_list_payment_requests(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool banktool_mark_payment_paid(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool banktool_cancel_payment_request(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
