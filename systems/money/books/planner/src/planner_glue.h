#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_SRC_PLANNER_GLUE_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_SRC_PLANNER_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/planner/src/planner_part.h"

const bankbook_book *planner_read_book(const ev_view *view);
const recon_matches *planner_read_matches(const ev_view *view);
const monthend_months *planner_read_months(const ev_view *view);
const money_ledger_shared_ledger *planner_read_ledger(const ev_view *view);
const money_invoices_slice *planner_read_invoices(const ev_view *view);
const money_bank_bank *planner_read_bank(const ev_view *view);

enum {
    PLANNER_MEMBER_ADDED_BYTES = sizeof(books_recon_member_added),
    PLANNER_DISSOLVED_BYTES = sizeof(books_recon_dissolved),
    PLANNER_SET_PAYMENT_BYTES = sizeof(invoices_set_payment),
    PLANNER_ANSWERED_BYTES = sizeof(books_answered)
};

bool planner_emit_recon_rejected(ev_out *out, const books_recon_rejected *event);
bool planner_emit_voided(ev_out *out, const books_bankbook_voided *event);
bool planner_emit_bankbook_rejected(ev_out *out, const books_bankbook_rejected *event);
bool planner_emit_payment_marked(ev_out *out, const bank_payreq_payment_marked *event);
bool planner_emit_payreq_rejected(ev_out *out, const bank_payreq_rejected *event);
unsigned char *planner_emit_member_added(ev_out *out, const books_recon_member_added *event, uint32_t tail_bytes);
unsigned char *planner_emit_dissolved(ev_out *out, const books_recon_dissolved *event, uint32_t tail_bytes);
unsigned char *planner_emit_set_payment(ev_out *out, const invoices_set_payment *event, uint32_t tail_bytes);
unsigned char *planner_emit_answered_match(ev_out *out, const books_answered *event, uint32_t tail_bytes);
bool planner_put_member_added(ev_out *out, const books_recon_member_added *event, core_str_t note);
bool planner_put_dissolved(ev_out *out, const books_recon_dissolved *event, core_str_t reason);
bool planner_put_set_payment(ev_out *out, const invoices_set_payment *event, core_str_t note);
bool planner_put_answered_match(ev_out *out, const books_answered *event, core_str_t text);

#endif
