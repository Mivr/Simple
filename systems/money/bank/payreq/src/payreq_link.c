#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/src/payreq_inner.h"

static uint8_t request_status(const money_bank_bank *bank, uint32_t request) {
    int32_t paid_day = 0;
    switch (money_bank_request_state(bank, request, &paid_day)) {
    case MONEY_BANK_REQUESTED: return MONEY_INVOICES_REQUEST_REQUESTED;
    case MONEY_BANK_PAID: return MONEY_INVOICES_REQUEST_PAID;
    case MONEY_BANK_CANCELLED: return MONEY_INVOICES_REQUEST_CANCELLED;
    default: return MONEY_INVOICES_REQUEST_UNKNOWN;
    }
}

static bool entry_live(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(ledger, entry);
    return record != NULL && (record->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

static money_invoices_link link_of(const payreq_books *books, const money_invoices_record *record) {
    money_invoices_link link;
    memset(&link, 0, sizeof link);
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = request_status(books->bank, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER && entry_live(books->ledger, record->paid_ref)) link.entry_live = 1;
    return link;
}

uint8_t payreq_link_reason(const payreq_books *books, uint32_t invoice, uint32_t request) {
    const money_invoices_record *record = money_invoices_record_of(books->invoices, invoice);
    money_invoices_link link;
    if (invoice == 0 || invoice > INVOICES_ID_MAX || record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST && record->paid_ref == request) return PAYREQ_LINKED;
    if (money_invoices_state_of(books->invoices, invoice) != INVOICES_READ) return INVOICES_REJECT_NOT_PAYABLE;
    if (record->kind == INVOICES_KIND_CREDIT_NOTE) return INVOICES_REJECT_NOT_PAYABLE;
    link = link_of(books, record);
    if (money_invoices_link_live(books->invoices, invoice, &link)) return INVOICES_REJECT_ALREADY_LINKED;
    return PAYREQ_LINKED;
}

static bool send_link(ev_out *out, uint32_t invoice, const bank_answered_requests *answered) {
    invoices_set_payment payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = answered->request;
    payment.person = answered->call.ticket.person;
    payment.paid_by = INVOICES_PAID_BY_REQUEST;
    if (payreq_emit_set_payment(out, &payment, 0) == NULL) return false;
    ev_commit(out);
    return true;
}

bool payreq_link(ev_out *out, const payreq_books *books, const bank_payreq_request *event,
                 bank_answered_requests *answered) {
    for (uint32_t index = 0; index < event->invoice_count && index < BANK_INVOICES_MAX; index++) {
        uint32_t invoice = event->invoices[index];
        answered->link_reasons[index] = payreq_link_reason(books, invoice, answered->request);
        if (invoice == 0 || invoice > INVOICES_ID_MAX) continue;
        if (!send_link(out, invoice, answered)) return false;
    }
    return true;
}
