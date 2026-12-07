#ifndef SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_MODEL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/books/view_export/view_export.h"

enum { MODEL_TEXT_BYTES = 65536, MODEL_COUNT_BYTES = 1048576, MODEL_EXPLAIN_BYTES = 2048, MODEL_MEMBERS = 32 };

typedef struct model_state {
    const monthend_months *months;
    const bankbook_book *book;
    const recon_matches *matches;
    const fiscal_book *fiscal;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    bool complete;
    uint8_t reserved[7];
} model_state;

typedef struct model_reply {
    bool silent;
    bool is_error;
    uint8_t reserved[6];
    core_str_t text;
} model_reply;

typedef struct model_call {
    const books_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} model_call;

typedef struct model_text {
    char *text;
    size_t used;
    size_t cap;
    bool overflow;
    uint8_t reserved[7];
} model_text;

typedef struct model_csv {
    model_text *out;
    const model_state *state;
    int32_t month;
    uint32_t offset;
    size_t mark;
    uint32_t index;
    uint32_t shown;
    uint32_t not_shown;
    uint32_t rows_done;
    uint32_t entries;
    uint32_t counts;
    uint32_t not_matched;
    bool paging;
    uint8_t reserved[3];
    int64_t in_cents;
    int64_t out_cents;
} model_csv;

typedef void (*model_part)(model_csv *csv);

model_reply view_export_model_answered(const model_state *state, const model_call *call);

void view_export_model_put(model_text *out, const char *text);
void model_put_str(model_text *out, core_str_t text);
void model_put_number(model_text *out, uint64_t value);
void view_export_model_put_cents(model_text *out, int64_t cents);
void view_export_model_put_euro(model_text *out, int64_t cents);
void model_put_day(model_text *out, int64_t day);
void view_export_model_put_month(model_text *out, int64_t day);
void model_put_clock(model_text *out, int64_t utc);
void view_export_model_put_count(model_text *out, uint64_t count, const char *one, const char *many);
void model_put_account(model_text *out, const model_state *state, uint32_t account);
void model_put_device(model_text *out, const model_state *state, uint8_t device);
const char *model_kind_word(uint8_t kind);
const char *model_register_word(uint8_t register_kind);
const char *model_vendor_word(uint8_t vendor);
void view_export_model_put_person(model_text *out, const model_state *state, uint32_t person);

void model_csv_start(model_csv *csv, model_text *out, const model_state *state, int32_t month);
void model_csv_head(model_csv *csv, const char *names);
void model_csv_begin(model_csv *csv);
void model_csv_end(model_csv *csv);
void model_csv_finish(model_csv *csv);
void model_csv_quoted(model_csv *csv, core_str_t value);
void model_csv_date(model_csv *csv, int32_t day);
void model_csv_cents(model_csv *csv, int64_t cents);
void model_csv_number(model_csv *csv, uint64_t value);
void model_csv_next(model_csv *csv);
void model_csv_empty(model_csv *csv, size_t count);
model_csv view_export_model_counted(const model_state *state, int32_t month, model_part part);

void model_put_extension(model_text *out, const model_state *state, uint32_t file);
void model_put_target(model_text *out, const model_state *state, uint32_t invoice);
core_str_t model_eik(const money_invoices_record *record);
bool model_documented(const model_state *state, uint32_t match);
core_str_t model_explain(const model_state *state, recon_ref subject);
int64_t model_cash_without_documents(const model_state *state, int32_t month);

void model_files(model_csv *csv);
void model_bank(model_csv *csv);
void model_fiscal(model_csv *csv);
void model_purchases(model_csv *csv);
void model_cash(model_csv *csv);
void model_manifest(model_text *out, const model_state *state, int32_t month);
void view_export_model_accounts(model_text *out, const model_state *state, int32_t month);
void model_devices(model_text *out, const model_state *state, int32_t month);

#endif
