#ifndef SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_MODEL_H
#define SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { MODEL_TITLE_MAX = 32, MODEL_NO_LINK = 0xFF };

typedef struct model_world {
    const money_bank_bank *bank;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    const payreq_raises *raises;
    uint16_t system;
} model_world;

typedef struct model_answer {
    uint8_t outcome;
    uint8_t reason;
    uint32_t request;
    uint32_t sent;
    uint32_t sent_ids[BANK_INVOICES_MAX];
    uint8_t links[BANK_INVOICES_MAX];
} model_answer;

typedef struct model_raise {
    bool raised;
    uint16_t kind;
    uint32_t subject;
    int32_t night;
    int64_t amount_cents;
    char title[MODEL_TITLE_MAX];
    uint32_t title_bytes;
} model_raise;

typedef struct model_ask {
    const bank_payreq_request *request;
    uint32_t tail_bytes;
    int64_t time_us;
} model_ask;

bool model_now_s(int64_t time_us, int64_t *now_s);
bool payreq_model_iban_valid(const char *iban, uint8_t length);
uint8_t payreq_model_link(const model_world *world, uint32_t invoice, uint32_t request);
model_answer payreq_model_request(const model_world *world, const model_ask *ask);
model_answer payreq_model_mark(const model_world *world, const bank_payreq_mark_paid *paid, int64_t time_us);
model_answer model_cancel(const model_world *world, const bank_payreq_cancel *cancel, int64_t time_us);

const money_bank_request *model_request_of(const money_bank_bank *bank, uint32_t request);
model_raise payreq_model_tick(const model_world *world, int64_t time_us);
model_raise payreq_model_refusal(const model_world *world, const ev_step_refused *refusal);

void payreq_model_fold_raise(payreq_raises *raises, uint16_t kind, const uint8_t *subject, uint64_t seq);
void payreq_model_fold_opened(payreq_raises *raises, uint16_t kind, const uint8_t *subject);
void payreq_model_fold_release(payreq_raises *raises, uint16_t kind, const uint8_t *subject);
void model_fold_reason(payreq_reasons *reasons, const bank_payreq_reason_set *reason, const char *text,
                       uint32_t tail_bytes);

#endif
