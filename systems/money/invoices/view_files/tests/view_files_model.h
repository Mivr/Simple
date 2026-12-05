#ifndef SYSTEMS_MONEY_INVOICES_VIEW_FILES_TESTS_VIEW_FILES_MODEL_H
#define SYSTEMS_MONEY_INVOICES_VIEW_FILES_TESTS_VIEW_FILES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { FMODEL_CAP = 70000, FMODEL_BUDGET = 24000 };

typedef struct {
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const money_bank_bank *bank;
    const money_venue_venue *venue;
    int64_t now_seconds;
    int32_t today;
    uint32_t reserved;
} fmodel_world;

typedef struct {
    char bytes[FMODEL_CAP];
    size_t len;
} fmodel_text;

typedef struct {
    const fmodel_world *world;
    const invoices_answered_files *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool bound;
} fmodel_call;

void fmodel_put(fmodel_text *text, const char *literal);
void fmodel_put_bytes(fmodel_text *text, const void *bytes, size_t count);
void fmodel_put_str(fmodel_text *text, core_str_t value);
void fmodel_put_u64(fmodel_text *text, uint64_t value);
void fmodel_put_cents(fmodel_text *text, int64_t cents);
void fmodel_put_euro(fmodel_text *text, int64_t cents);
void fmodel_put_date(fmodel_text *text, int64_t day);
void fmodel_put_time(fmodel_text *text, int64_t utc);
void fmodel_put_currency(fmodel_text *text, uint16_t currency);
void fmodel_put_amount(fmodel_text *text, int64_t cents, uint16_t currency, bool with_euro);
void fmodel_put_hex(fmodel_text *text, const uint8_t *bytes, size_t count);
void fmodel_put_count(fmodel_text *text, uint64_t count, const char *one, const char *many);
void fmodel_put_or(fmodel_text *text, core_str_t value, bool missing, const char *fallback);
void fmodel_put_person(fmodel_text *text, const fmodel_world *world, uint32_t person);
void fmodel_put_names(fmodel_text *text, uint32_t fields);
core_str_t fmodel_field_name(uint8_t field);
core_str_t fmodel_slot_text(const fmodel_world *world, uint32_t invoice, uint8_t field);

uint8_t fmodel_request_status(const fmodel_world *world, uint32_t request);
bool fmodel_entry_live(const fmodel_world *world, uint32_t entry);
uint8_t fmodel_pay_state(const fmodel_world *world, uint32_t invoice);
void fmodel_put_state(fmodel_text *text, const fmodel_world *world, uint32_t invoice);
void fmodel_put_pay(fmodel_text *text, const fmodel_world *world, uint32_t invoice);
void fmodel_put_due(fmodel_text *text, const fmodel_world *world, uint32_t invoice);
bool fmodel_missing_text(const fmodel_world *world, uint32_t invoice, uint8_t field);

void fmodel_put_file_line(fmodel_text *text, const fmodel_world *world, uint32_t invoice);
void fmodel_put_invoice_line(fmodel_text *text, const fmodel_world *world, uint32_t invoice);
void fmodel_put_checks(fmodel_text *text, const fmodel_world *world, uint32_t invoice);
void fmodel_put_warning(fmodel_text *text, const fmodel_world *world);

bool fmodel_replies(const fmodel_call *call);
bool fmodel_reply(const fmodel_call *call, fmodel_text *text, bool *is_error);
bool fmodel_broken_text(fmodel_text *text);
bool fmodel_waiting(const fmodel_call *call, fmodel_text *text);
bool fmodel_file(const fmodel_call *call, fmodel_text *text);
bool fmodel_reading(const fmodel_call *call, fmodel_text *text);

#endif
