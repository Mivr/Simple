#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_SRC_VIEW_CASH_BOOKS_GLUE_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_BOOKS_SRC_VIEW_CASH_BOOKS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/view_cash_books/view_cash_books.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

typedef struct {
    const money_answered_cash_books *answered;
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    view_cash_books_scratch *scratch;
    core_str_t text;
} view_cash_books_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_cash_books_plan;

typedef struct {
    const char *one;
    const char *many;
} view_cash_books_noun;

typedef struct {
    core_str_t text;
    bool missing;
    bool complete;
} view_cash_books_note;

typedef struct {
    const view_cash_books_subject *subject;
    uint64_t offset;
    uint32_t limit;
    uint32_t reserved;
} view_cash_books_paging;

const money_ledger_shared_ledger *view_cash_books_read_ledger(const ev_view *view);
const money_sales_shared_sales *view_cash_books_read_sales(const ev_view *view);
const money_venue_venue *view_cash_books_read_venue(const ev_view *view);
unsigned char *view_cash_books_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
void view_cash_books_on_answered(const ev_view *view, const ev_head *head, const money_answered_cash_books *event, ev_out *out);
view_cash_books_plan view_cash_books_plan_for(const view_cash_books_subject *subject, uint32_t tail_bytes);

void view_cash_books_put_date(rows *builder, int32_t night);
void view_cash_books_put_weekday(rows *builder, int32_t night);
void view_cash_books_put_time(rows *builder, int64_t utc);
void view_cash_books_put_person(rows *builder, const money_venue_venue *venue, uint32_t person);
void view_cash_books_put_verdict(rows *builder, int64_t difference);
void view_cash_books_put_direction(rows *builder, uint8_t direction);
void view_cash_books_put_signed(rows *builder, uint8_t key, int64_t cents);
void view_cash_books_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_cash_books_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset, const view_cash_books_noun *noun);
void view_cash_books_put_reference(rows *builder, const char *label, uint32_t number);
void view_cash_books_put_note(rows *builder, const view_cash_books_note *note);
void view_cash_books_put_nearly_full(rows *builder, const money_ledger_shared_ledger *ledger);
void view_cash_books_put_pieces(rows *builder, const money_ledger_shared_count *count);
uint32_t view_cash_books_budget_left(uint32_t closing_bytes);

void view_cash_books_put_entry_line(rows *builder, const view_cash_books_subject *subject, const money_ledger_shared_view *line);
void view_cash_books_put_count_line(rows *builder, const view_cash_books_subject *subject,
                                    const money_ledger_shared_count_view *view);
void view_cash_books_put_since_line(rows *builder, const money_ledger_shared_count_view *view);
void view_cash_books_put_till(rows *builder, const view_cash_books_subject *subject);

void view_cash_books_fill_list(rows *builder, const void *subject);
void view_cash_books_fill_balance(rows *builder, const void *subject);
void view_cash_books_fill_summary(rows *builder, const void *subject);
void view_cash_books_fill_counts(rows *builder, const void *subject);
void view_cash_books_fill_bad_arguments(rows *builder, const void *subject);
void view_cash_books_fill_internal(rows *builder, const void *subject);
void view_cash_books_fill_broken(rows *builder, const void *subject);

#endif
