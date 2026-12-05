#ifndef SYSTEMS_MONEY_BOOKS_VIEW_STATUS_SRC_VIEW_STATUS_GLUE_H
#define SYSTEMS_MONEY_BOOKS_VIEW_STATUS_SRC_VIEW_STATUS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/view_status/view_status.h"

typedef struct {
    const books_answered *answered;
    monthcheck_inputs reads;
    core_str_t text;
    view_status_scratch *scratch;
    int32_t today;
    uint8_t listed;
    uint8_t figured;
    uint8_t reserved[2];
} view_status_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t silent;
    uint8_t needs_list;
    uint8_t reserved[5];
} view_status_plan;

typedef struct {
    uint8_t object;
    uint8_t reason;
    uint8_t item;
    uint8_t reserved;
    int32_t month_day;
    int32_t ready_day;
    uint32_t not_ready;
} view_status_refusal;

typedef struct {
    const char *one;
    const char *many;
} view_status_noun;

enum { VIEW_STATUS_OBJECT_MARK = 0, VIEW_STATUS_OBJECT_CLOSE = 1, VIEW_STATUS_OBJECT_REOPEN = 2 };

const bankbook_book *view_status_read_book(const ev_view *view);
const monthend_months *view_status_read_months(const ev_view *view);
const recon_matches *view_status_read_matches(const ev_view *view);
const fiscal_book *view_status_read_fiscal(const ev_view *view);
const money_ledger_shared_ledger *view_status_read_ledger(const ev_view *view);
const money_invoices_slice *view_status_read_invoices(const ev_view *view);
const money_sales_shared_sales *view_status_read_sales(const ev_view *view);
const money_venue_venue *view_status_read_venue(const ev_view *view);
unsigned char *view_status_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_status_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
view_status_plan view_status_plan_for(const view_status_subject *subject, uint32_t tail_bytes);
bool view_status_readable(const view_status_subject *subject);
void view_status_collect(view_status_subject *subject);
int32_t view_status_today(const ev_head *head);

int32_t view_status_clamped_day(int64_t day);
void view_status_put_date(rows *builder, int64_t day);
void view_status_put_month(rows *builder, int64_t day);
void view_status_put_number(rows *builder, uint64_t value);
void view_status_put_euro(rows *builder, int64_t cents);
void view_status_put_money(rows *builder, int64_t cents, uint16_t currency);
void view_status_put_count(rows *builder, uint64_t count, const view_status_noun *noun);
void view_status_put_clock(rows *builder, int64_t utc);
void view_status_put_person(rows *builder, const money_venue_venue *venue, uint32_t person);
void view_status_put_account(rows *builder, const bankbook_book *book, uint8_t account);
void view_status_put_device(rows *builder, const fiscal_book *book, uint8_t device);
void view_status_put_item_name(rows *builder, uint8_t item);
void view_status_put_kind(rows *builder, uint8_t kind);
uint16_t view_status_currency_of(const bankbook_book *book, uint8_t account);
core_str_t view_status_note_of(const char *bytes, size_t cap);

void view_status_put_gap(rows *builder, const view_status_subject *subject, const monthcheck_item *item);
void view_status_put_money_gap(rows *builder, const monthcheck_item *item);
bool view_status_money_gap_known(uint8_t code);
void view_status_put_shift_gap(rows *builder, const view_status_subject *subject, const monthcheck_item *item);
void view_status_put_not_set_up(rows *builder, const monthcheck_item *item);
void view_status_put_item_line(rows *builder, const view_status_subject *subject, uint8_t item);

void view_status_put_words(rows *builder, const view_status_refusal *refusal);
void view_status_put_refusal(rows *builder, const view_status_refusal *refusal);
void view_status_put_not_ready(rows *builder, const view_status_refusal *refusal);
view_status_refusal view_status_refusal_of(const books_answered *answered, uint8_t object);

void view_status_fill_text(rows *builder, const void *subject);
void view_status_fill_broken(rows *builder, const void *subject);
void view_status_fill_status(rows *builder, const void *subject);
void view_status_fill_confirm(rows *builder, const void *subject);
void view_status_fill_close(rows *builder, const void *subject);
void view_status_fill_close_broken(rows *builder, const void *subject);
void view_status_fill_reopen(rows *builder, const void *subject);

#endif
