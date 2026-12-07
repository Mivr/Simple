#ifndef SYSTEMS_MONEY_BANK_VIEW_REQUESTS_SRC_VIEW_REQUESTS_GLUE_H
#define SYSTEMS_MONEY_BANK_VIEW_REQUESTS_SRC_VIEW_REQUESTS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/money/bank/view_requests/view_requests.h"

typedef struct view_requests_subject {
    const bank_answered_requests *answered;
    const money_bank_bank *bank;
    const money_invoices_slice *invoices;
    const money_venue_venue *venue;
    const wallet_book *wallet;
    const payreq_reasons *reasons;
    view_requests_scratch *scratch;
    core_str_t text;
    int32_t today;
    uint32_t reserved;
} view_requests_subject;

typedef struct view_requests_plan {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_requests_plan;

typedef struct view_requests_pay {
    core_str_t iban;
    core_str_t reason;
    int64_t cents;
} view_requests_pay;

typedef struct view_requests_noun {
    const char *one;
    const char *many;
} view_requests_noun;

const money_bank_bank *view_requests_read_bank(const ev_view *view);
const money_invoices_slice *view_requests_read_invoices(const ev_view *view);
const money_venue_venue *view_requests_read_venue(const ev_view *view);
const wallet_book *view_requests_read_wallet(const ev_view *view);
const payreq_reasons *view_requests_read_reasons(const ev_view *view);
unsigned char *view_requests_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void view_requests_on_answered(const ev_view *view, const ev_head *head, const bank_answered_requests *event, ev_out *out);
view_requests_plan view_requests_plan_for(const view_requests_subject *subject);
int32_t view_requests_today_of(int64_t time_us);

bool view_requests_books_held(const view_requests_subject *subject);
bool view_requests_read_holds(const view_requests_subject *subject);
bool view_requests_requested_holds(const view_requests_subject *subject);
bool view_requests_closed_holds(const view_requests_subject *subject);
bool view_requests_request_refusal_holds(const view_requests_subject *subject);
bool view_requests_close_refusal_holds(const view_requests_subject *subject);

void view_requests_fill_bad_arguments(rows *builder, const void *subject);
void view_requests_fill_broken(rows *builder, const void *subject);
void view_requests_fill_not_recorded(rows *builder, const void *subject);
void view_requests_fill_list(rows *builder, const void *subject);
void view_requests_fill_one(rows *builder, const void *subject);
void view_requests_fill_requested(rows *builder, const void *subject);
void view_requests_fill_marked(rows *builder, const void *subject);
void view_requests_fill_cancelled(rows *builder, const void *subject);
void view_requests_fill_request_refused(rows *builder, const void *subject);
void view_requests_fill_close_refused(rows *builder, const void *subject);

core_str_t view_requests_iban_of(const money_bank_request *record);
void view_requests_put_number(rows *builder, uint64_t value);
void view_requests_put_state(rows *builder, const view_requests_subject *subject, const money_bank_request *record);
void view_requests_put_request_line(rows *builder, const view_requests_subject *subject, const money_bank_request *record);
void view_requests_put_pay_block(rows *builder, const view_requests_subject *subject, const view_requests_pay *pay);
core_str_t view_requests_reason_of(const view_requests_subject *subject, uint32_t request);

#endif
