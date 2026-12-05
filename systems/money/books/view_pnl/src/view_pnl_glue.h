#ifndef SYSTEMS_MONEY_BOOKS_VIEW_PNL_SRC_VIEW_PNL_GLUE_H
#define SYSTEMS_MONEY_BOOKS_VIEW_PNL_SRC_VIEW_PNL_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_pnl/view_pnl.h"

typedef struct {
    const monthend_months *months;
    const bankbook_book *book;
    const recon_matches *matches;
    const fiscal_book *fiscal;
    const money_ledger_shared_ledger *ledger;
    const money_invoices_slice *invoices;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    const money_bank_bank *bank;
    view_pnl_scratch *scratch;
} view_pnl_inputs;

typedef struct {
    int64_t sales;
    int64_t tips;
    int64_t purchases[VIEW_PNL_CLASS_SLOTS];
    int64_t fees;
    int64_t salaries;
    int64_t contributions;
    int64_t other_taxes;
    int64_t vat_paid;
    int64_t undocumented[VIEW_PNL_UNDOCUMENTED_KINDS];
    uint32_t unclassified_eiks;
    uint32_t fee_invoices;
    uint32_t not_counted;
    uint8_t sales_from[VIEW_PNL_REGISTERS];
    uint8_t reserved[5];
} view_pnl_figures;

typedef struct {
    const books_answered *answered;
    view_pnl_inputs reads;
    core_str_t text;
    view_pnl_figures figures;
} view_pnl_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t silent;
    uint8_t reserved[6];
} view_pnl_plan;

typedef struct {
    const char *one;
    const char *many;
} view_pnl_noun;

enum {
    VIEW_PNL_FROM_REPORTS = 1,
    VIEW_PNL_FROM_ZSUMS = 2,
    VIEW_PNL_FROM_PRINTED = 4,
    VIEW_PNL_FROM_RECEIPTS = 8
};

const monthend_months *view_pnl_read_months(const ev_view *view);
const bankbook_book *view_pnl_read_book(const ev_view *view);
const recon_matches *view_pnl_read_matches(const ev_view *view);
const fiscal_book *view_pnl_read_fiscal(const ev_view *view);
const money_ledger_shared_ledger *view_pnl_read_ledger(const ev_view *view);
const money_invoices_slice *view_pnl_read_invoices(const ev_view *view);
const money_sales_shared_sales *view_pnl_read_sales(const ev_view *view);
const money_venue_venue *view_pnl_read_venue(const ev_view *view);
const money_bank_bank *view_pnl_read_bank(const ev_view *view);
unsigned char *view_pnl_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_pnl_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
view_pnl_plan view_pnl_plan_for(const view_pnl_subject *subject, uint32_t tail_bytes);
monthcheck_inputs view_pnl_check_inputs(const view_pnl_inputs *reads);

int32_t view_pnl_clamped_day(int64_t day);
int64_t view_pnl_sum(int64_t first, int64_t second);
int64_t view_pnl_sub(int64_t first, int64_t second);
int64_t view_pnl_negate(int64_t value);
int64_t view_pnl_magnitude(int64_t value);
void view_pnl_put_date(rows *builder, int64_t day);
void view_pnl_put_month(rows *builder, int64_t day);
void view_pnl_put_amount(rows *builder, int64_t cents);
void view_pnl_put_euro(rows *builder, int64_t cents);
void view_pnl_put_number(rows *builder, uint64_t value);
void view_pnl_put_count(rows *builder, uint64_t count, const view_pnl_noun *noun);
void view_pnl_put_figure(rows *builder, int64_t cents, bool applies);

void view_pnl_fill_text(rows *builder, const void *subject);
void view_pnl_fill_broken(rows *builder, const void *subject);
void view_pnl_fill_class(rows *builder, const void *subject);
void view_pnl_fill_pnl(rows *builder, const void *subject);
void view_pnl_put_refusal(rows *builder, uint8_t reason);
void view_pnl_put_notes(rows *builder, const view_pnl_subject *subject);

bool view_pnl_eik_is(const money_invoices_record *record, core_str_t eik);
bool view_pnl_counted(const view_pnl_inputs *reads, uint32_t invoice, int32_t month);
uint8_t view_pnl_class_of(const view_pnl_inputs *reads, const money_invoices_record *record);
bool view_pnl_purchase_euro(const money_invoices_record *record, int64_t *euro);
void view_pnl_sums(view_pnl_subject *subject, int32_t month);
void view_pnl_add_sales(const view_pnl_inputs *reads, int32_t month, view_pnl_figures *figures);
int64_t view_pnl_result(const view_pnl_figures *figures);

#endif
