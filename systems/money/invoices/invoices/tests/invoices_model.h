#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_MODEL_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices/tests/invoices_bench.h"

enum { MODEL_VALID = 0, MODEL_SAME = 0xFF, MODEL_NO_SLOT = 0xFF };

typedef struct model_output {
    uint32_t count;
    bench_record record[BENCH_RECORDS];
} model_output;

typedef struct model_world {
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
} model_world;

typedef struct model_run {
    const model_world *world;
    const bench_record *request;
    int64_t seconds;
    model_output *output;
} model_run;

typedef struct model_text {
    const unsigned char *bytes;
    uint32_t length;
} model_text;

typedef struct model_payment {
    uint32_t invoice;
    uint32_t reference;
    uint32_t person;
    uint8_t paid_by;
    model_text note;
} model_payment;

typedef struct model_parts {
    model_text part[4];
    bool split;
} model_parts;

void invoices_model_handle(const model_world *world, const bench_record *request, int64_t time_us, model_output *output);

bool model_call_ok(const call_request *call);
bool model_zero(const void *bytes, uint32_t count);
bool model_text_ok(model_text text);
bool model_drive_ok(model_text text);
bool model_vat_ok(model_text text);
bool model_code_ok(uint8_t field, const char *text, uint32_t length);
bool invoices_model_day_ok(int32_t day);
bool model_cents_ok(int32_t cents);
model_text model_tail(const bench_record *request, uint32_t fixed, uint32_t skip, uint32_t length);
bool model_tail_is(const bench_record *request, uint32_t fixed, uint32_t total);

const money_invoices_record *model_record(const money_invoices_slice *slice, uint32_t invoice);
uint32_t invoices_model_used(const money_invoices_slice *slice);
uint32_t model_free(const money_invoices_slice *slice);
uint32_t model_need(const money_invoices_slice *slice, uint32_t invoice, uint8_t slot, uint32_t length);
bool model_iban_lost(const money_invoices_slice *slice, const char *iban, uint32_t length);
uint8_t invoices_model_state(const money_invoices_record *record);
uint8_t invoices_model_request_status(const money_bank_bank *bank, uint32_t request);
const money_ledger_shared_record *model_entry(const money_ledger_shared_ledger *ledger, uint32_t entry);
bool model_live(const model_world *world, const money_invoices_record *record);
uint8_t invoices_model_pay_state(const model_world *world, const money_invoices_record *record);
uint32_t model_clamp(uint32_t value, uint32_t most);

void invoices_model_put(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes);
void invoices_model_put_text(model_output *output, model_text text);
void model_reject(model_output *output, uint32_t invoice, uint32_t reference, uint16_t command);
void model_reason(model_output *output, uint8_t reason);

model_parts model_split(const bench_record *request, uint32_t fixed, const uint16_t *lengths, uint32_t count);
bool model_parts_ok(const model_parts *parts, uint32_t count, uint32_t vat_index);
bool model_codes_ok(const char *eik, uint32_t eik_len, const char *bic, uint32_t bic_len);
uint8_t model_values_problem(const int32_t *days, const int32_t *cents);

void model_file(const model_run *run);
void model_reading(const model_run *run);
void model_correct(const model_run *run);
void model_link(const model_run *run);
void model_unlink(const model_run *run);
void model_set(const model_run *run);
void invoices_model_mark(const model_run *run);
uint8_t model_payment_problem(const model_world *world, const model_payment *payment, int64_t seconds);
void model_payment_fact(model_output *output, const model_payment *payment);

#endif
