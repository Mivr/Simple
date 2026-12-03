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
    MONTHCHECK_SLOT_NOTIFY_REJECTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

enum { MONTHCHECK_RAISE_BYTES = 32 };

_Static_assert(sizeof(notify_raise) == MONTHCHECK_RAISE_BYTES, "notify.raise is 32 bytes");
_Static_assert(NOTIFY_SUBJECT_BYTES == BOOKS_SUBJECT_BYTES, "a books subject is a notify subject");

const monthcheck_bank *monthcheck_read_bank(const ev_view *view);
const monthcheck_months *monthcheck_read_months(const ev_view *view);
const monthcheck_raises *monthcheck_read_raises(const ev_view *view);
const recon_matches *monthcheck_read_matches(const ev_view *view);
const fiscal_book *monthcheck_read_fiscal(const ev_view *view);
const money_ledger_shared_ledger *monthcheck_read_ledger(const ev_view *view);
const money_invoices_slice *monthcheck_read_invoices(const ev_view *view);
const money_sales_shared_sales *monthcheck_read_sales(const ev_view *view);
const money_venue_venue *monthcheck_read_venue(const ev_view *view);

unsigned char *monthcheck_emit_notify_raise(ev_out *out, const notify_raise *event, uint32_t tail_bytes);
bool monthcheck_emit_raise_refused(ev_out *out, const books_raise_refused *event);

void monthcheck_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void monthcheck_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void monthcheck_bank_on_account_set(monthcheck_bank *state, const ev_head *head,
                                    const books_bankbook_account_set *event);
void monthcheck_bank_on_statement_set(monthcheck_bank *state, const ev_head *head,
                                      const books_bankbook_statement_set *event);
void monthcheck_bank_on_line_set(monthcheck_bank *state, const ev_head *head, const books_bankbook_line_set *event);
void monthcheck_bank_on_voided(monthcheck_bank *state, const ev_head *head, const books_bankbook_voided *event);
void monthcheck_months_on_marked(monthcheck_months *state, const ev_head *head, const books_monthend_marked *event);
void monthcheck_months_on_closed(monthcheck_months *state, const ev_head *head, const books_monthend_closed *event);
void monthcheck_months_on_reopened(monthcheck_months *state, const ev_head *head,
                                   const books_monthend_reopened *event);
void monthcheck_raises_on_raise(monthcheck_raises *state, const ev_head *head, const notify_raise *event);
void monthcheck_raises_on_opened(monthcheck_raises *state, const ev_head *head, const notify_opened *event);
void monthcheck_raises_on_rejected(monthcheck_raises *state, const ev_head *head, const notify_rejected *event);
void monthcheck_raises_on_raise_refused(monthcheck_raises *state, const ev_head *head,
                                        const books_raise_refused *event);

#endif
