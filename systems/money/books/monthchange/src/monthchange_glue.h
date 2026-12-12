#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHANGE_SRC_MONTHCHANGE_GLUE_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHANGE_SRC_MONTHCHANGE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    MONTHCHANGE_SLOT_NOTIFY_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    MONTHCHANGE_SLOT_NOTIFY_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    MONTHCHANGE_SLOT_NOTIFY_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    MONTHCHANGE_SLOT_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS
};

enum { MONTHCHANGE_RAISE_BYTES = 32 };

_Static_assert(sizeof(notify_raise) == MONTHCHANGE_RAISE_BYTES, "notify.raise is 32 bytes");
_Static_assert(NOTIFY_SUBJECT_BYTES == BOOKS_SUBJECT_BYTES, "a books subject is a notify subject");

const monthchange_raises *monthchange_read_raises(const ev_view *view);
const bankbook_book *monthchange_read_book(const ev_view *view);
const monthend_months *monthchange_read_months(const ev_view *view);
const recon_matches *monthchange_read_matches(const ev_view *view);
const fiscal_book *monthchange_read_fiscal(const ev_view *view);
const money_ledger_shared_ledger *monthchange_read_ledger(const ev_view *view);
const money_invoices_slice *monthchange_read_invoices(const ev_view *view);
const money_sales_shared_sales *monthchange_read_sales(const ev_view *view);
const money_venue_venue *monthchange_read_venue(const ev_view *view);

unsigned char *monthchange_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);
bool monthchange_emit_raise_refused(ev_out *out, const books_raise_refused *event);

void monthchange_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void monthchange_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void monthchange_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void monthchange_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out);
void monthchange_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out);
void monthchange_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out);
void monthchange_on_answered_batch(const ev_view *view, const ev_head *head, const books_answered_batch *event, ev_out *out);
void monthchange_on_entry_added(const ev_view *view, const ev_head *head, const money_ledger_entry_added *event, ev_out *out);
void monthchange_on_entry_voided(const ev_view *view, const ev_head *head, const money_ledger_entry_voided *event, ev_out *out);
void monthchange_on_file_added(const ev_view *view, const ev_head *head, const invoices_file_added *event, ev_out *out);
void monthchange_on_reading_set(const ev_view *view, const ev_head *head, const invoices_reading_set *event, ev_out *out);
void monthchange_on_corrected(const ev_view *view, const ev_head *head, const invoices_corrected *event, ev_out *out);
void monthchange_on_marked(const ev_view *view, const ev_head *head, const invoices_marked *event, ev_out *out);
void monthchange_on_payment_set(const ev_view *view, const ev_head *head, const invoices_payment_set *event, ev_out *out);
void monthchange_on_receipt_set(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out);
void monthchange_on_night_totals(const ev_view *view, const ev_head *head, const money_sales_night_totals *event, ev_out *out);
void monthchange_on_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out);
void monthchange_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out);
void monthchange_on_event_removed(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out);
void monthchange_on_event_series_set(const ev_view *view, const ev_head *head, const calendar_put_event_series *event,
                                     ev_out *out);
void monthchange_on_position_set(const ev_view *view, const ev_head *head, const staff_position *event, ev_out *out);
void monthchange_on_defaults_set(const ev_view *view, const ev_head *head, const staff_defaults *event, ev_out *out);
void monthchange_on_row_set(const ev_view *view, const ev_head *head, const staff_shift_row *event, ev_out *out);
void monthchange_on_row_dropped(const ev_view *view, const ev_head *head, const staff_row_drop *event, ev_out *out);
void monthchange_on_event_frozen(const ev_view *view, const ev_head *head, const staff_frozen *event, ev_out *out);

void monthchange_raises_on_raise(monthchange_raises *state, const ev_head *head, const notify_raise *event);
void monthchange_raises_on_opened(monthchange_raises *state, const ev_head *head, const notify_opened *event);
void monthchange_raises_on_rejected(monthchange_raises *state, const ev_head *head, const notify_rejected *event);
void monthchange_raises_on_raise_refused(monthchange_raises *state, const ev_head *head, const books_raise_refused *event);
void monthchange_raises_on_started(monthchange_raises *state, const ev_head *head, const ev_started *event);
void monthchange_raises_on_clock_tick(monthchange_raises *state, const ev_head *head, const clock_tick *event);
void monthchange_raises_on_clock_wake(monthchange_raises *state, const ev_head *head, const clock_wake *event);

#endif
