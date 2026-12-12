#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_SRC_MONTHCHECK_GLUE_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_SRC_MONTHCHECK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/books/monthcheck/monthcheck.h"

enum {
    MONTHCHECK_SLOT_NOTIFY_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    MONTHCHECK_SLOT_NOTIFY_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    MONTHCHECK_SLOT_NOTIFY_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    MONTHCHECK_SLOT_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS
};

enum { MONTHCHECK_RAISE_BYTES = 32 };

_Static_assert(sizeof(notify_raise) == MONTHCHECK_RAISE_BYTES, "notify.raise is 32 bytes");
_Static_assert(NOTIFY_SUBJECT_BYTES == BOOKS_SUBJECT_BYTES, "a books subject is a notify subject");

const monthcheck_raises *monthcheck_read_raises(const ev_view *view);
const bankbook_book *monthcheck_read_book(const ev_view *view);
const monthend_months *monthcheck_read_months(const ev_view *view);
const recon_matches *monthcheck_read_matches(const ev_view *view);
const fiscal_book *monthcheck_read_fiscal(const ev_view *view);
const money_ledger_shared_ledger *monthcheck_read_ledger(const ev_view *view);
const money_invoices_slice *monthcheck_read_invoices(const ev_view *view);
const money_sales_shared_sales *monthcheck_read_sales(const ev_view *view);
const money_venue_venue *monthcheck_read_venue(const ev_view *view);

unsigned char *monthcheck_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);
bool monthcheck_emit_raise_refused(ev_out *out, const books_raise_refused *event);
bool monthcheck_emit_monthend_closed(ev_out *out, const books_monthend_closed *event);
bool monthcheck_emit_monthend_rejected(ev_out *out, const books_monthend_rejected *event);
bool monthcheck_emit_answered_status(ev_out *out, const books_answered *event);

void monthcheck_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void monthcheck_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void monthcheck_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void monthcheck_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out);
void monthcheck_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out);
void monthcheck_post_lifted(const ev_view *view, ev_out *out);
void monthcheck_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
void monthcheck_on_answered_batch(const ev_view *view, const ev_head *head, const books_answered_batch *event,
                                  ev_out *out);
void monthcheck_on_entry_added(const ev_view *view, const ev_head *head, const money_ledger_entry_added *event,
                               ev_out *out);
void monthcheck_on_entry_voided(const ev_view *view, const ev_head *head, const money_ledger_entry_voided *event,
                                ev_out *out);
void monthcheck_on_count_recorded(const ev_view *view, const ev_head *head, const money_ledger_count_recorded *event,
                                  ev_out *out);
void monthcheck_on_receipt_set(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out);
void monthcheck_on_night_totals(const ev_view *view, const ev_head *head, const money_sales_night_totals *event,
                                ev_out *out);
void monthcheck_on_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out);
void monthcheck_on_close(const ev_view *view, const ev_head *head, const books_monthend_close *event, ev_out *out);

void monthcheck_raises_on_raise(monthcheck_raises *state, const ev_head *head, const notify_raise *event);
void monthcheck_raises_on_opened(monthcheck_raises *state, const ev_head *head, const notify_opened *event);
void monthcheck_raises_on_rejected(monthcheck_raises *state, const ev_head *head, const notify_rejected *event);
void monthcheck_raises_on_raise_refused(monthcheck_raises *state, const ev_head *head,
                                        const books_raise_refused *event);
void monthcheck_raises_on_started(monthcheck_raises *state, const ev_head *head, const ev_started *event);
void monthcheck_raises_on_clock_tick(monthcheck_raises *state, const ev_head *head, const clock_tick *event);
void monthcheck_raises_on_clock_wake(monthcheck_raises *state, const ev_head *head, const clock_wake *event);

#endif
