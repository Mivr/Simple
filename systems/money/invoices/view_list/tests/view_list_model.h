#ifndef SYSTEMS_MONEY_INVOICES_VIEW_LIST_TESTS_VIEW_LIST_MODEL_H
#define SYSTEMS_MONEY_INVOICES_VIEW_LIST_TESTS_VIEW_LIST_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { MODEL_CAP = 70000, MODEL_BUDGET = 24000, MODEL_GROUPS = 512 };

typedef struct model_world {
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    int64_t now_seconds;
    int32_t today;
    uint32_t reserved;
} model_world;

typedef struct model_text {
    char bytes[MODEL_CAP];
    size_t len;
} model_text;

typedef struct model_group {
    uint32_t first;
    uint32_t invoices;
    uint32_t requested;
    int64_t euro_cents;
} model_group;

typedef struct model_call {
    const model_world *world;
    const invoices_answered_list *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool bound;
} model_call;

void view_list_model_put(model_text *text, const char *literal);
void view_list_model_put_bytes(model_text *text, const void *bytes, size_t count);
void view_list_model_put_str(model_text *text, core_str_t value);
void model_put_u64(model_text *text, uint64_t value);
void view_list_model_put_cents(model_text *text, int64_t cents);
void model_put_euro(model_text *text, int64_t cents);
void model_put_date(model_text *text, int64_t day);
void model_put_time(model_text *text, int64_t utc);
void model_put_currency(model_text *text, uint16_t currency);
void model_put_amount(model_text *text, int64_t cents, uint16_t currency, bool with_euro);
void model_put_hex(model_text *text, const uint8_t *bytes, size_t count);
void model_put_count(model_text *text, uint64_t count, const char *one, const char *many);
void model_put_or(model_text *text, core_str_t value, bool missing, const char *fallback);
void model_put_person(model_text *text, const model_world *world, uint32_t person);
void model_put_names(model_text *text, uint32_t fields);
core_str_t model_field_name(uint8_t field);
core_str_t model_slot_text(const model_world *world, uint32_t invoice, uint8_t field);

uint8_t model_request_status(const model_world *world, uint32_t request);
bool model_entry_live(const model_world *world, uint32_t entry);
uint8_t model_pay_state(const model_world *world, uint32_t invoice);
void model_put_state(model_text *text, const model_world *world, uint32_t invoice);
void model_put_pay(model_text *text, const model_world *world, uint32_t invoice);
void model_put_due(model_text *text, const model_world *world, uint32_t invoice);
bool model_missing_text(const model_world *world, uint32_t invoice, uint8_t field);

void model_put_file_line(model_text *text, const model_world *world, uint32_t invoice);
void model_put_invoice_line(model_text *text, const model_world *world, uint32_t invoice);
void model_put_checks(model_text *text, const model_world *world, uint32_t invoice);
void model_put_warning(model_text *text, const model_world *world);
void model_put_field_lines(model_text *text, const model_world *world, uint32_t invoice);
void model_put_cash_entry(model_text *text, const model_world *world, uint32_t entry, bool show_voided);
void model_put_cash_candidates(model_text *text, const model_world *world, uint32_t invoice);
int64_t model_linked_euro(const model_world *world, uint32_t entry);

bool view_list_model_list(const model_call *call, model_text *text);
bool view_list_model_get(const model_call *call, model_text *text);
bool view_list_model_change(const model_call *call, model_text *text, bool *is_error);
bool view_list_model_reply(const model_call *call, model_text *text, bool *is_error);
bool model_broken_text(model_text *text);

#endif
