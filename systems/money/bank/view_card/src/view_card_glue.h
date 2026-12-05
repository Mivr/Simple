#ifndef SYSTEMS_MONEY_BANK_VIEW_CARD_SRC_VIEW_CARD_GLUE_H
#define SYSTEMS_MONEY_BANK_VIEW_CARD_SRC_VIEW_CARD_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/bank/view_card/view_card.h"

typedef struct {
    const bank_answered_card *answered;
    const money_bank_bank *bank;
    const money_sales_shared_sales *sales;
    const wallet_book *wallet;
    view_card_scratch *scratch;
    core_str_t text;
    int32_t tonight;
    uint32_t reserved;
} view_card_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_card_plan;

typedef struct {
    const char *one;
    const char *many;
} view_card_noun;

typedef struct {
    const money_bank_night *viva;
    const money_sales_shared_night *fiscal;
    int64_t viva_cents;
    int64_t fiscal_cents;
} view_card_pair;

typedef struct {
    size_t viva_count;
    size_t fiscal_count;
    size_t viva_at;
    size_t fiscal_at;
} view_card_walk;

typedef struct {
    size_t nights;
    int64_t viva_cents;
    int64_t fiscal_cents;
} view_card_totals;

typedef struct {
    uint32_t first;
    uint32_t listed;
    uint32_t suggestions_bytes;
    uint32_t limit;
} view_card_page;

const money_bank_bank *view_card_read_bank(const ev_view *view);
const money_sales_shared_sales *view_card_read_sales(const ev_view *view);
const wallet_book *view_card_read_wallet(const ev_view *view);
unsigned char *view_card_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
void view_card_on_answered(const ev_view *view, const ev_head *head, const bank_answered_card *event, ev_out *out);
view_card_plan view_card_plan_for(const view_card_subject *subject, uint32_t tail_bytes);
int32_t view_card_tonight_of(int64_t time_us);

int32_t view_card_clamped_day(int64_t day);
int64_t view_card_clamped_moment(int64_t utc);
int64_t view_card_sum(int64_t first, int64_t second);
int64_t view_card_sub(int64_t first, int64_t second);
int64_t view_card_negated(int64_t value);
void view_card_put_date(rows *builder, int64_t day);
void view_card_put_weekday(rows *builder, int32_t night, bool full_name);
void view_card_put_night(rows *builder, int32_t night);
void view_card_put_time(rows *builder, int64_t utc);
void view_card_put_money(rows *builder, int64_t cents, uint16_t currency);
void view_card_put_signed_money(rows *builder, int64_t cents, uint16_t currency);
void view_card_put_eur(rows *builder, int64_t cents);
void view_card_put_count(rows *builder, uint64_t count, const view_card_noun *noun);
void view_card_put_uuid(rows *builder, const uint8_t identity[BANK_ID_BYTES]);
void view_card_put_account(rows *builder, const uint8_t account[BANK_ID_BYTES]);
void view_card_put_text_or_dash(rows *builder, uint8_t key, core_str_t value);
void view_card_put_difference(rows *builder, int64_t difference, bool sentence);
void view_card_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset);
uint32_t view_card_limit(uint32_t start);
uint32_t view_card_budget_after(uint32_t limit, uint32_t first, uint32_t second);

void view_card_fill_card(rows *builder, const void *subject);
void view_card_fill_wallet(rows *builder, const void *subject);
void view_card_fill_bad_arguments(rows *builder, const void *subject);
void view_card_fill_internal(rows *builder, const void *subject);
void view_card_fill_broken(rows *builder, const void *subject);
void view_card_fill_night(rows *builder, const view_card_subject *subject);
void view_card_fill_list(rows *builder, const view_card_subject *subject);
void view_card_put_unmatched(rows *builder, const view_card_subject *subject, uint32_t start);
void view_card_put_txns(rows *builder, const view_card_subject *subject, size_t wallet_count);
uint16_t view_card_currency_of(const view_card_subject *subject, size_t wallet_count, uint64_t wallet);

#endif
