#ifndef SYSTEMS_MONEY_INVOICES_WATCH_SRC_WATCH_GLUE_H
#define SYSTEMS_MONEY_INVOICES_WATCH_SRC_WATCH_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    WATCH_SLOT_NOTIFY_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    WATCH_SLOT_NOTIFY_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    WATCH_SLOT_NOTIFY_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    WATCH_SLOT_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS
};

enum { WATCH_RAISE_BYTES = 32, WATCH_RAISE_REFUSED_BYTES = 24 };

_Static_assert(sizeof(notify_raise) == WATCH_RAISE_BYTES, "notify.raise is 32 bytes");
_Static_assert(sizeof(invoices_raise_refused) == WATCH_RAISE_REFUSED_BYTES, "invoices.raise_refused is 24 bytes");

const watch_raises *watch_read_raises(const ev_view *view);
const money_invoices_slice *watch_read_invoices(const ev_view *view);
const money_bank_bank *watch_read_bank(const ev_view *view);
const money_ledger_shared_ledger *watch_read_ledger(const ev_view *view);

unsigned char *watch_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);
bool watch_emit_raise_refused(ev_out *out, const invoices_raise_refused *event);

void watch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void watch_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void watch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void watch_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out);
void watch_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out);
void watch_on_answered_files(const ev_view *view, const ev_head *head, const invoices_answered_files *event,
                             ev_out *out);
void watch_on_answered_list(const ev_view *view, const ev_head *head, const invoices_answered_list *event,
                            ev_out *out);
void watch_on_payment_set(const ev_view *view, const ev_head *head, const invoices_payment_set *event, ev_out *out);
void watch_on_payreq_added(const ev_view *view, const ev_head *head, const bank_payreq_added *event, ev_out *out);
void watch_on_payment_marked(const ev_view *view, const ev_head *head, const bank_payreq_payment_marked *event,
                             ev_out *out);
void watch_on_cancel_recorded(const ev_view *view, const ev_head *head, const bank_payreq_cancel_recorded *event,
                              ev_out *out);
void watch_on_entry_added(const ev_view *view, const ev_head *head, const money_ledger_entry_added *event,
                          ev_out *out);
void watch_on_entry_voided(const ev_view *view, const ev_head *head, const money_ledger_entry_voided *event,
                           ev_out *out);

void watch_raises_on_raise(watch_raises *state, const ev_head *head, const notify_raise *event, ev_bytes tail);
void watch_raises_on_opened(watch_raises *state, const ev_head *head, const notify_opened *event, ev_bytes tail);
void watch_raises_on_rejected(watch_raises *state, const ev_head *head, const notify_rejected *event);
void watch_raises_on_raise_refused(watch_raises *state, const ev_head *head, const invoices_raise_refused *event);
void watch_raises_on_started(watch_raises *state, const ev_head *head, const ev_started *event);
void watch_raises_on_clock_tick(watch_raises *state, const ev_head *head, const clock_tick *event);
void watch_raises_on_clock_wake(watch_raises *state, const ev_head *head, const clock_wake *event);

#endif
