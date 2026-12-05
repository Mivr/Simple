#ifndef SYSTEMS_MONEY_BOOKS_VIEW_LINES_SRC_VIEW_LINES_GLUE_H
#define SYSTEMS_MONEY_BOOKS_VIEW_LINES_SRC_VIEW_LINES_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_lines/view_lines.h"

typedef struct {
    size_t window;
    size_t count;
    size_t listed;
    size_t open_count;
    int64_t in_cents;
    int64_t out_cents;
    int64_t open_cents;
} view_lines_totals;

typedef struct {
    const bankbook_book *book;
    const recon_matches *matches;
    const money_ledger_shared_ledger *ledger;
    view_lines_scratch *scratch;
} view_lines_reads;

typedef struct {
    const books_answered *answered;
    view_lines_reads reads;
    core_str_t text;
    view_lines_totals totals;
} view_lines_subject;

typedef struct {
    const books_answered_batch *answered;
    const unsigned char *results;
    const bankbook_book *book;
} view_lines_batch_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t silent;
    uint8_t reserved[6];
} view_lines_plan;

typedef struct {
    uint8_t object;
    uint8_t reason;
    uint8_t account;
    uint8_t reserved;
    uint32_t subject;
    int32_t day;
} view_lines_refusal;

typedef struct {
    const char *one;
    const char *many;
} view_lines_noun;

typedef struct {
    size_t skipped;
    size_t shown;
    bool cut;
} view_lines_page;

enum { VIEW_LINES_OBJECT_ACCOUNT = 0, VIEW_LINES_OBJECT_STATEMENT = 1, VIEW_LINES_OBJECT_LINE = 2, VIEW_LINES_OBJECT_TEXT = 3 };

const bankbook_book *view_lines_read_book(const ev_view *view);
const recon_matches *view_lines_read_matches(const ev_view *view);
const money_ledger_shared_ledger *view_lines_read_ledger(const ev_view *view);
unsigned char *view_lines_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_lines_on_answered_lines(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
void view_lines_on_answered_batch(const ev_view *view, const ev_head *head, const books_answered_batch *event,
                                  ev_out *out);
view_lines_plan view_lines_plan_for(const view_lines_subject *subject, uint32_t tail_bytes);
view_lines_plan view_lines_plan_batch(const view_lines_batch_subject *subject, uint32_t tail_bytes);
bool view_lines_write_failed(const view_lines_subject *subject);
bool view_lines_batch_succeeded(const view_lines_batch_subject *subject);

int32_t view_lines_clamped_day(int64_t day);
int64_t view_lines_sum(int64_t first, int64_t second);
int64_t view_lines_sub(int64_t first, int64_t second);
int64_t view_lines_magnitude(int64_t value);
void view_lines_put_date(rows *builder, int64_t day);
void view_lines_put_month(rows *builder, int64_t day);
void view_lines_put_amount(rows *builder, int64_t cents);
void view_lines_put_code(rows *builder, uint16_t currency);
void view_lines_put_sum(rows *builder, int64_t cents, uint16_t currency);
void view_lines_put_money(rows *builder, int64_t cents, uint16_t currency);
void view_lines_put_euro(rows *builder, int64_t cents);
void view_lines_put_count(rows *builder, uint64_t count, const view_lines_noun *noun);
void view_lines_put_number(rows *builder, uint64_t value);
void view_lines_put_label(rows *builder, const bankbook_book *book, uint32_t account);
void view_lines_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset);
uint16_t view_lines_currency_of(const bankbook_book *book, uint32_t account);
core_str_t view_lines_label_of(const books_bankbook_account_set *held);

void view_lines_put_words(rows *builder, const bankbook_book *book, const view_lines_refusal *refusal);
void view_lines_put_refusal(rows *builder, const bankbook_book *book, const view_lines_refusal *refusal);
void view_lines_fill_text(rows *builder, const void *subject);
void view_lines_fill_broken(rows *builder, const void *subject);
void view_lines_fill_accounts(rows *builder, const void *subject);
void view_lines_fill_set_account(rows *builder, const void *subject);
void view_lines_fill_statement(rows *builder, const void *subject);
void view_lines_fill_batch(rows *builder, const void *subject);
void view_lines_fill_lines(rows *builder, const void *subject);
void view_lines_put_account_line(rows *builder, const bankbook_book *book, uint32_t account);
void view_lines_put_not_recorded(rows *builder, const char *done);

void view_lines_collect(view_lines_subject *subject);
void view_lines_sort(const view_lines_subject *subject, size_t count);
bool view_lines_listed(const view_lines_subject *subject, uint32_t item);
void view_lines_put_item(rows *builder, const view_lines_subject *subject, uint32_t item);
int64_t view_lines_item_amount(const view_lines_subject *subject, uint32_t item);
bool view_lines_item_voided(const view_lines_subject *subject, uint32_t item);
bool view_lines_item_settled(const view_lines_subject *subject, uint32_t item);
int64_t view_lines_item_open(const view_lines_subject *subject, uint32_t item);
bool view_lines_in_transit(const recon_matches *matches, uint32_t match);

#endif
