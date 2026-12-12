#ifndef SYSTEMS_MONEY_BANK_PAYREQ_SRC_PAYREQ_GLUE_H
#define SYSTEMS_MONEY_BANK_PAYREQ_SRC_PAYREQ_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    PAYREQ_SLOT_NOTIFY_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PAYREQ_SLOT_NOTIFY_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PAYREQ_SLOT_NOTIFY_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PAYREQ_SLOT_RECEIPT_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + PAYREQ_BIND_RECEIPT_SET,
    PAYREQ_SLOT_NIGHT_TOTALS_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + PAYREQ_BIND_NIGHT_TOTALS_SET,
    PAYREQ_SLOT_NIGHT_TOTALS_DROPPED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + PAYREQ_BIND_NIGHT_TOTALS_DROPPED,
    PAYREQ_SLOT_TAKEN_UP_TO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + PAYREQ_BIND_TAKEN_UP_TO,
    PAYREQ_SLOT_SALES_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + PAYREQ_BIND_SALES_REJECTED
};

enum { PAYREQ_ADDED_BYTES = 56, PAYREQ_SET_PAYMENT_BYTES = 16, PAYREQ_ANSWERED_BYTES = 200, PAYREQ_RAISE_BYTES = 32 };

_Static_assert(sizeof(bank_payreq_added) == PAYREQ_ADDED_BYTES, "bank.payreq_added is 56 bytes");
_Static_assert(sizeof(invoices_set_payment) == PAYREQ_SET_PAYMENT_BYTES, "invoices.set_payment is 16 bytes");
_Static_assert(sizeof(bank_answered_requests) == PAYREQ_ANSWERED_BYTES, "bank.answered_requests is 200 bytes");
_Static_assert(sizeof(notify_raise) == PAYREQ_RAISE_BYTES, "notify.raise is 32 bytes");

const payreq_raises *payreq_read_raises(const ev_view *view);
const money_bank_bank *payreq_read_bank(const ev_view *view);
const money_invoices_slice *payreq_read_invoices(const ev_view *view);
const money_ledger_shared_ledger *payreq_read_ledger(const ev_view *view);
const money_sales_shared_sales *payreq_read_sales(const ev_view *view);

unsigned char *payreq_emit_added(ev_out *out, const bank_payreq_added *event, uint32_t tail_bytes);
unsigned char *payreq_emit_set_payment(ev_out *out, const invoices_set_payment *event, uint32_t tail_bytes);
bool payreq_emit_payment_marked(ev_out *out, const bank_payreq_payment_marked *event);
bool payreq_emit_cancel_recorded(ev_out *out, const bank_payreq_cancel_recorded *event);
bool payreq_emit_rejected(ev_out *out, const bank_payreq_rejected *event);
unsigned char *payreq_emit_answered(ev_out *out, const bank_answered_requests *event, uint32_t tail_bytes);
unsigned char *payreq_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);
bool payreq_emit_raise_refused(ev_out *out, const bank_raise_refused *event);

void payreq_on_request(const ev_view *view, const ev_head *head, const bank_payreq_request *event, ev_out *out);
void payreq_on_mark_paid(const ev_view *view, const ev_head *head, const bank_payreq_mark_paid *event, ev_out *out);
void payreq_on_cancel(const ev_view *view, const ev_head *head, const bank_payreq_cancel *event, ev_out *out);
void payreq_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void payreq_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void payreq_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void payreq_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out);
void payreq_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out);
void payreq_on_answered(const ev_view *view, const ev_head *head, const bank_answered_requests *event, ev_out *out);
void payreq_on_cardpay_sale_set(const ev_view *view, const ev_head *head, const bank_cardpay_sale *event, ev_out *out);
void payreq_on_cardpay_taken_up_to(const ev_view *view, const ev_head *head, const bank_cardpay_mark *event, ev_out *out);
void payreq_on_cardpay_rejected(const ev_view *view, const ev_head *head, const bank_cardpay_rejected *event, ev_out *out);
void payreq_on_receipt_set(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out);
void payreq_on_night_totals_set(const ev_view *view, const ev_head *head, const money_sales_night_totals *event, ev_out *out);
void payreq_on_night_totals_dropped(const ev_view *view, const ev_head *head, const money_sales_night_totals *event, ev_out *out);
void payreq_on_sales_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out);
void payreq_on_sales_rejected(const ev_view *view, const ev_head *head, const money_sales_rejected *event, ev_out *out);

void payreq_raises_on_raise(payreq_raises *state, const ev_head *head, const notify_raise *event, ev_bytes tail);
void payreq_raises_on_opened(payreq_raises *state, const ev_head *head, const notify_opened *event, ev_bytes tail);
void payreq_raises_on_rejected(payreq_raises *state, const ev_head *head, const notify_rejected *event);
void payreq_raises_on_raise_refused(payreq_raises *state, const ev_head *head, const bank_raise_refused *event);
void payreq_raises_on_started(payreq_raises *state, const ev_head *head, const ev_started *event);
void payreq_raises_on_clock_tick(payreq_raises *state, const ev_head *head, const clock_tick *event);
void payreq_raises_on_clock_wake(payreq_raises *state, const ev_head *head, const clock_wake *event);
void payreq_reasons_on_reason_set(payreq_reasons *state, const ev_head *head, const bank_payreq_reason_set *event,
                                  ev_bytes tail);

#endif
