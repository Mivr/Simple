#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

static bool view_requests_day_holds(int32_t day) {
    return day >= BANK_DAY_MIN && day <= BANK_DAY_MAX;
}

static bool view_requests_request_holds(uint32_t request) {
    return request >= 1u && request <= BANK_REQUESTS_MAX;
}

static bool view_requests_reason_holds(uint8_t reason) {
    return reason >= 1u && reason <= BANK_PAYREQ_REJECT_MAX;
}

bool view_requests_books_held(const view_requests_subject *subject) {
    return subject->bank != NULL && subject->invoices != NULL && subject->venue != NULL && subject->wallet != NULL &&
           subject->reasons != NULL;
}

bool view_requests_read_holds(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    if (answered->call.ticket.tool != VIEW_REQUESTS_TOOL_LIST || subject->text.len != 0u) return false;
    if (subject->scratch == NULL) return false;
    if (answered->status > BANK_LIST_CANCELLED || answered->request > BANK_REQUESTS_MAX) return false;
    if (answered->offset > BANK_REQUESTS_MAX) return false;
    return answered->request == 0u || money_bank_request_of(subject->bank, answered->request) != NULL;
}

bool view_requests_requested_holds(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    if (answered->call.ticket.tool != VIEW_REQUESTS_TOOL_REQUEST_PAYMENT || !view_requests_request_holds(answered->request)) {
        return false;
    }
    if (answered->amount_cents < 1 || answered->amount_cents > BANK_REQUEST_MAX_CENTS) return false;
    if (!view_requests_day_holds(answered->due_day) || answered->invoice_count > BANK_INVOICES_MAX) return false;
    if (answered->iban_len < BANK_IBAN_MIN || answered->iban_len > BANK_IBAN_MAX) return false;
    return subject->text.len >= 1u && subject->text.len <= BANK_REASON_MAX;
}

bool view_requests_closed_holds(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (tool != VIEW_REQUESTS_TOOL_MARK_PAID && tool != VIEW_REQUESTS_TOOL_CANCEL) return false;
    if (!view_requests_request_holds(answered->request) || subject->text.len != 0u) return false;
    if (money_bank_request_of(subject->bank, answered->request) == NULL) return false;
    return tool == VIEW_REQUESTS_TOOL_CANCEL || view_requests_day_holds(answered->paid_day);
}

static bool view_requests_plain_refusal(uint8_t refusal) {
    return refusal == BANK_REFUSAL_BENEFICIARY_GONE || refusal == BANK_REFUSAL_INVOICE_PAID ||
           refusal == BANK_REFUSAL_INVOICE_IN_REQUEST || refusal == BANK_REFUSAL_INVOICE_NOT_PAYABLE ||
           refusal == BANK_REFUSAL_INVOICE_NO_IBAN || refusal == BANK_REFUSAL_LIST_FULL;
}

bool view_requests_request_refusal_holds(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    if (answered->refusal == BANK_REFUSAL_NONE || answered->refusal == BANK_REFUSAL_NOT_VALID) {
        return subject->text.len == 0u && view_requests_reason_holds(answered->module_reason);
    }
    if (answered->refusal == BANK_REFUSAL_INVOICE_OTHER_IBAN) {
        return subject->text.len >= 1u && subject->text.len <= BANK_IBAN_MAX && answered->iban_len <= BANK_IBAN_MAX;
    }
    return subject->text.len == 0u && view_requests_plain_refusal(answered->refusal);
}

bool view_requests_close_refusal_holds(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    if (subject->text.len != 0u) return false;
    switch (answered->refusal) {
    case BANK_REFUSAL_NONE:
    case BANK_REFUSAL_NOT_VALID:
        return view_requests_reason_holds(answered->module_reason);
    case BANK_REFUSAL_REQUEST_PAID:
        return view_requests_request_holds(answered->request) && (answered->paid_day == 0 || view_requests_day_holds(answered->paid_day));
    case BANK_REFUSAL_REQUEST_CANCELLED:
        return view_requests_request_holds(answered->request);
    default:
        return false;
    }
}
