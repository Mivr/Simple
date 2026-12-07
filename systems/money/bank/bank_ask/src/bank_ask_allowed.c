#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

typedef struct bank_ask_refusal {
    bank_answered_requests answered;
    core_str_t named;
} bank_ask_refusal;

static uint8_t bank_ask_request_status(const money_bank_bank *bank, uint32_t request) {
    switch (money_bank_request_state(bank, request, NULL)) {
    case MONEY_BANK_REQUESTED: return MONEY_INVOICES_REQUEST_REQUESTED;
    case MONEY_BANK_PAID: return MONEY_INVOICES_REQUEST_PAID;
    case MONEY_BANK_CANCELLED: return MONEY_INVOICES_REQUEST_CANCELLED;
    default: return MONEY_INVOICES_REQUEST_UNKNOWN;
    }
}

static bool bank_ask_entry_live(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(ledger, entry);
    return record != NULL && (record->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

static money_invoices_link bank_ask_link_of(const bank_ask_books *books, const money_invoices_record *record) {
    money_invoices_link link;
    memset(&link, 0, sizeof link);
    if (record == NULL) return link;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = bank_ask_request_status(books->bank, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER && bank_ask_entry_live(books->ledger, record->paid_ref)) {
        link.entry_live = 1;
    }
    return link;
}

static uint8_t bank_ask_payable(const bank_ask_books *books, uint32_t invoice, uint32_t *other_request) {
    const money_invoices_record *record = money_invoices_record_of(books->invoices, invoice);
    money_invoices_link link = bank_ask_link_of(books, record);
    uint8_t state = money_invoices_pay_state(books->invoices, invoice, &link);
    if (state == INVOICES_PAY_UNPAID) return BANK_REFUSAL_NONE;
    if (state == INVOICES_PAY_PAID) return BANK_REFUSAL_INVOICE_PAID;
    if (state != INVOICES_PAY_REQUESTED || record == NULL) return BANK_REFUSAL_INVOICE_NOT_PAYABLE;
    *other_request = record->paid_ref;
    return BANK_REFUSAL_INVOICE_IN_REQUEST;
}

static bool bank_ask_same_iban(core_str_t named, const bank_payreq_request *request) {
    return named.len == request->iban_len && memcmp(named.ptr, request->iban, named.len) == 0;
}

static uint8_t bank_ask_iban_named(const bank_ask_books *books, uint32_t invoice, const bank_payreq_request *request,
                                   core_str_t *named) {
    core_str_t iban = money_invoices_iban_of(books->invoices, invoice);
    if (iban.len == 0u || iban.ptr == NULL) return BANK_REFUSAL_INVOICE_NO_IBAN;
    if (bank_ask_same_iban(iban, request)) return BANK_REFUSAL_NONE;
    *named = iban.len > BANK_IBAN_MAX ? (core_str_t){iban.ptr, BANK_IBAN_MAX} : iban;
    return BANK_REFUSAL_INVOICE_OTHER_IBAN;
}

static bool bank_ask_invoices_payable(const bank_ask_books *books, const bank_ask_asking *asking,
                                      bank_ask_refusal *refusal) {
    const bank_payreq_request *request = &asking->request;
    for (uint32_t index = 0; index < request->invoice_count && index < BANK_INVOICES_MAX; index++) {
        refusal->answered.invoice = request->invoices[index];
        refusal->answered.refusal = bank_ask_payable(books, request->invoices[index], &refusal->answered.other_request);
        if (refusal->answered.refusal != BANK_REFUSAL_NONE) return false;
    }
    for (uint32_t index = 0; index < request->invoice_count && index < BANK_INVOICES_MAX; index++) {
        refusal->answered.invoice = request->invoices[index];
        refusal->answered.refusal = bank_ask_iban_named(books, request->invoices[index], request, &refusal->named);
        if (refusal->answered.refusal != BANK_REFUSAL_NONE) return false;
    }
    refusal->answered.invoice = 0;
    return true;
}

static bool bank_ask_allowed(const bank_ask_books *books, const bank_ask_asking *asking, bank_ask_refusal *refusal) {
    if (asking->payee != NULL && (asking->payee->flags & BANK_BENEFICIARY_GONE) != 0u) {
        memcpy(refusal->answered.account, asking->payee->account, BANK_ID_BYTES);
        refusal->answered.refusal = BANK_REFUSAL_BENEFICIARY_GONE;
        return false;
    }
    if (!bank_ask_invoices_payable(books, asking, refusal)) return false;
    if (money_bank_requests_full(books->bank)) {
        refusal->answered.refusal = BANK_REFUSAL_LIST_FULL;
        return false;
    }
    if (asking->request.iban_len >= BANK_IBAN_MIN && asking->request.iban_len <= BANK_IBAN_MAX) return true;
    refusal->answered.refusal = BANK_REFUSAL_NOT_VALID;
    refusal->answered.module_reason = BANK_PAYREQ_REJECT_BAD_IBAN;
    return false;
}

static void bank_ask_refuse_request(const bank_ask_run *run, const bank_ask_asking *asking, bank_ask_refusal *refusal) {
    refusal->answered.outcome = BANK_OUTCOME_REFUSED;
    refusal->answered.iban_len = asking->request.iban_len;
    memcpy(refusal->answered.iban, asking->request.iban, BANK_IBAN_MAX);
    bank_ask_answer_requests(run, &refusal->answered, refusal->named);
}

void bank_ask_send_request(const bank_ask_run *run, bank_ask_asking *asking) {
    bank_ask_refusal refusal;
    unsigned char *tail = NULL;
    memset(&refusal, 0, sizeof refusal);
    if (!bank_ask_allowed(run->books, asking, &refusal)) {
        bank_ask_refuse_request(run, asking, &refusal);
        return;
    }
    tail = bank_ask_emit_bank_payreq_request(run->out, &asking->request, asking->request.reason_len);
    if (tail == NULL) return;
    memcpy(tail, asking->reason.ptr, asking->request.reason_len);
    ev_commit(run->out);
}
