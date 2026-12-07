#ifndef SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_SRC_VIEW_EXPORT_GLUE_H
#define SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_SRC_VIEW_EXPORT_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/money/books/books_labels/books_labels.h"
#include "systems/money/books/view_export/view_export.h"

typedef struct view_export_inputs {
    const monthend_months *months;
    const bankbook_book *book;
    const recon_matches *matches;
    const fiscal_book *fiscal;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    view_export_scratch *scratch;
} view_export_inputs;

typedef struct view_export_subject {
    const books_answered *answered;
    view_export_inputs reads;
    core_str_t text;
} view_export_subject;

typedef struct view_export_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t silent;
    uint8_t reserved[6];
} view_export_plan;

typedef struct view_export_csv {
    rows *builder;
    const view_export_inputs *reads;
    int64_t in_cents;
    int64_t out_cents;
    int32_t month;
    uint32_t offset;
    uint32_t index;
    uint32_t shown;
    uint32_t not_shown;
    uint32_t rows_done;
    uint32_t entries;
    uint32_t counts;
    uint32_t not_matched;
    uint32_t reserved;
    rows mark;
} view_export_csv;

typedef void (*view_export_part)(view_export_csv *csv);

extern const books_labels_keys view_export_label_keys;

const monthend_months *view_export_read_months(const ev_view *view);
const bankbook_book *view_export_read_book(const ev_view *view);
const recon_matches *view_export_read_matches(const ev_view *view);
const fiscal_book *view_export_read_fiscal(const ev_view *view);
const money_ledger_shared_ledger *view_export_read_ledger(const ev_view *view);
const money_invoices_slice *view_export_read_invoices(const ev_view *view);
const money_sales_shared_sales *view_export_read_sales(const ev_view *view);
const money_venue_venue *view_export_read_venue(const ev_view *view);
unsigned char *view_export_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_export_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
view_export_plan view_export_plan_for(const view_export_subject *subject, uint32_t tail_bytes);

void view_export_fill_text(rows *builder, const void *subject);
void view_export_fill_broken(rows *builder, const void *subject);
void view_export_fill_refused(rows *builder, const void *subject);
void view_export_fill_export(rows *builder, const void *subject);

void view_export_csv_start(view_export_csv *csv, rows *builder, const view_export_inputs *reads, int32_t month);
void view_export_csv_head(view_export_csv *csv, const char *names);
void view_export_csv_begin(view_export_csv *csv);
void view_export_csv_end(view_export_csv *csv);
void view_export_csv_finish(const view_export_csv *csv);
void view_export_csv_text(view_export_csv *csv, core_str_t value);
void view_export_csv_word(view_export_csv *csv, const char *value);
void view_export_csv_literal(view_export_csv *csv, const char *value);
void view_export_csv_amount(view_export_csv *csv, int64_t cents);
void view_export_csv_number(view_export_csv *csv, uint64_t value);
void view_export_csv_date(view_export_csv *csv, int32_t day);
void view_export_csv_next(view_export_csv *csv);
void view_export_csv_empty(view_export_csv *csv, size_t count);

void view_export_put_account(rows *builder, const bankbook_book *book, uint32_t account);
void view_export_put_device(rows *builder, const fiscal_book *book, uint8_t device);
void view_export_put_extension(rows *builder, const view_export_inputs *reads, uint32_t file);
void view_export_put_target(rows *builder, const view_export_inputs *reads, uint32_t invoice);
core_str_t view_export_eik_of(const money_invoices_record *record);
uint8_t view_export_class_of(const view_export_inputs *reads, const money_invoices_record *record);
void view_export_explain(core_buf_t *text, const view_export_inputs *reads, recon_ref subject);
void view_export_put_explained(view_export_csv *csv, recon_ref subject);
int64_t view_export_cash_without_documents(const view_export_inputs *reads, int32_t month);
void view_export_put_both_held(rows *builder, const view_export_inputs *reads, uint8_t device, int32_t month);

void view_export_manifest(rows *builder, const view_export_inputs *reads, int32_t month);
void view_export_put_accounts(rows *builder, const view_export_inputs *reads, int32_t month);
void view_export_put_devices(rows *builder, const view_export_inputs *reads, int32_t month);
void view_export_files(view_export_csv *csv);
void view_export_bank(view_export_csv *csv);
void view_export_fiscal(view_export_csv *csv);
void view_export_purchases(view_export_csv *csv);
void view_export_cash(view_export_csv *csv);

#endif
