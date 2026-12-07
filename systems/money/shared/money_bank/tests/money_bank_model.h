#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_MODEL_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { MODEL_NIGHTS = 2048, MODEL_KEPT = 8192, MODEL_REQUESTS = 2048, MODEL_POOL = 131072, MODEL_REASON = 140 };

typedef struct model_night {
    int32_t night;
    uint32_t sales;
    uint32_t other_sales;
    uint32_t not_counted;
    uint32_t refused;
    int64_t amount;
    int64_t tip;
    int64_t other;
    int64_t commission;
    int64_t not_counted_amount;
} model_night;

typedef struct model_request {
    uint32_t requested_by;
    int64_t requested_at;
    int32_t amount;
    int32_t due_day;
    int32_t paid_day;
    uint32_t closed_by;
    int64_t closed_at;
    uint8_t status;
    uint8_t paid_by;
    uint8_t iban_len;
    uint8_t text_missing;
    char iban[BANK_IBAN_MAX];
    uint8_t txn[BANK_ID_BYTES];
    uint32_t reason_len;
    char reason[MODEL_REASON];
} model_request;

typedef struct model {
    model_night night[MODEL_NIGHTS];
    bank_cardpay_sale kept[MODEL_KEPT];
    model_request request[MODEL_REQUESTS];
    int64_t taken_up_to;
    int64_t newest;
    int32_t frozen;
    uint32_t n_nights;
    uint32_t n_kept;
    uint32_t kept_next;
    uint32_t n_requests;
    uint32_t pool_used;
    uint32_t n_rejected;
    uint32_t n_request_rejected;
    uint32_t n_reason_refused;
} model;

typedef struct model_fact {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    unsigned char bytes[256];
} model_fact;

void money_bank_model_apply(model *wanted, const model_fact *fact);
void model_apply_sale(model *wanted, const bank_cardpay_sale *sale);
void model_apply_mark(model *wanted, const bank_cardpay_mark *mark);
void model_apply_rejected(model *wanted, const bank_cardpay_rejected *rejected);
void model_apply_added(model *wanted, const model_fact *fact);
void model_apply_paid(model *wanted, const bank_payreq_payment_marked *paid, int64_t seconds);
void model_apply_cancelled(model *wanted, const bank_payreq_cancel_recorded *cancelled, int64_t seconds);

uint32_t money_bank_model_used(uint32_t count, uint32_t cap);
void money_bank_model_count(uint32_t *counter);
int64_t money_bank_model_seconds(int64_t time_us);

void money_bank_model_preset(model *wanted, uint8_t selector, uint32_t raw);
void model_export(const model *wanted, money_bank_bank *state);
void model_compare(const model *wanted, const money_bank_bank *state);

#endif
