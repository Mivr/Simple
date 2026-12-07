#ifndef SYSTEMS_MONEY_INVOICES_VIEW_LIST_SRC_VIEW_LIST_GLUE_H
#define SYSTEMS_MONEY_INVOICES_VIEW_LIST_SRC_VIEW_LIST_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/invoices/invoices_lines/invoices_lines.h"
#include "systems/money/invoices/view_list/view_list.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct view_list_subject {
    const invoices_answered_list *answered;
    invoices_lines_world world;
    view_list_scratch *scratch;
    core_str_t text;
    core_str_t supplier;
} view_list_subject;

typedef struct view_list_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_list_plan;

typedef struct view_list_totals {
    int64_t euro_cents;
    uint32_t invoices;
    uint32_t other;
    uint32_t duplicates;
    uint32_t groups;
    uint32_t matched;
    uint8_t status;
    uint8_t reserved[7];
} view_list_totals;

typedef struct view_list_filter {
    uint8_t status;
    int32_t from_day;
    int32_t to_day;
    core_str_t supplier;
} view_list_filter;

unsigned char *view_list_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
const money_invoices_slice *view_list_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *view_list_read_ledger(const ev_view *view);
const money_bank_bank *view_list_read_bank(const ev_view *view);
const money_venue_venue *view_list_read_venue(const ev_view *view);

void view_list_on_answered_list(const ev_view *view, const ev_head *head, const invoices_answered_list *event, ev_out *out);
view_list_plan view_list_plan_for(const view_list_subject *subject, uint32_t tail_bytes);
bool view_list_holds(const view_list_subject *subject);
bool view_list_refusal_needs_record(uint16_t tool, uint8_t reason);

void view_list_put_refusal(rows *builder, const char *what, uint8_t reason);
void view_list_put_request_active(rows *builder, const view_list_subject *subject, bool in_request_words);

void view_list_fill_bad_arguments(rows *builder, const void *subject);
void view_list_fill_broken(rows *builder, const void *subject);
void view_list_fill_list(rows *builder, const void *subject);
void view_list_fill_get(rows *builder, const void *subject);
void view_list_fill_correct(rows *builder, const void *subject);
void view_list_fill_correct_refused(rows *builder, const void *subject);
void view_list_fill_link(rows *builder, const void *subject);
void view_list_fill_link_refused(rows *builder, const void *subject);
void view_list_fill_unlink(rows *builder, const void *subject);
void view_list_fill_unlink_refused(rows *builder, const void *subject);
void view_list_fill_mark(rows *builder, const void *subject);
void view_list_fill_mark_refused(rows *builder, const void *subject);

void view_list_put_field_lines(rows *builder, const view_list_subject *subject, uint32_t invoice);

void view_list_put_cash_entry(rows *builder, const view_list_subject *subject, uint32_t entry, bool show_voided);
void view_list_put_cash_candidates(rows *builder, const view_list_subject *subject, uint32_t invoice);
void view_list_put_entry_check(rows *builder, const view_list_subject *subject, uint32_t entry);
int64_t view_list_linked_euro(const view_list_subject *subject, uint32_t entry);

bool view_list_matches(const view_list_subject *subject, const view_list_filter *filter, uint32_t invoice);
view_list_filter view_list_filter_of(const view_list_subject *subject);
view_list_totals view_list_gather(const view_list_subject *subject, const view_list_filter *filter);
void view_list_put_totals(rows *builder, const view_list_subject *subject, const view_list_totals *totals);

#endif
