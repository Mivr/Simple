#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/tests/view_requests_model.h"

static bool day_ok(int64_t day) {
    return day >= BANK_DAY_MIN && day <= BANK_DAY_MAX;
}

static bool request_ok(uint32_t request) {
    return request >= 1u && request <= BANK_REQUESTS_MAX;
}

static bool reason_ok(uint8_t reason) {
    return reason >= 1u && reason <= BANK_PAYREQ_REJECT_MAX;
}

bool rqm_read_valid(const rqm_state *state, const bank_answered_requests *answered) {
    if (answered->call.ticket.tool != VIEW_REQUESTS_TOOL_LIST) return false;
    if (answered->status > BANK_LIST_CANCELLED || answered->request > BANK_REQUESTS_MAX || answered->offset > BANK_REQUESTS_MAX) return false;
    if (answered->request == 0u) return true;
    return answered->request <= state->bank->n_requests;
}

bool rqm_requested_valid(const bank_answered_requests *answered, core_str_t tail) {
    if (answered->call.ticket.tool != VIEW_REQUESTS_TOOL_REQUEST_PAYMENT || !request_ok(answered->request)) return false;
    if (answered->amount_cents < 1 || answered->amount_cents > BANK_REQUEST_MAX_CENTS) return false;
    if (!day_ok(answered->due_day) || answered->invoice_count > BANK_INVOICES_MAX) return false;
    if (answered->iban_len < BANK_IBAN_MIN || answered->iban_len > BANK_IBAN_MAX) return false;
    return tail.len >= 1u && tail.len <= BANK_REASON_MAX;
}

bool rqm_closed_valid(const rqm_state *state, const bank_answered_requests *answered) {
    uint16_t tool = answered->call.ticket.tool;
    bool known = request_ok(answered->request) && answered->request <= state->bank->n_requests;
    if (tool != VIEW_REQUESTS_TOOL_MARK_PAID && tool != VIEW_REQUESTS_TOOL_CANCEL) return false;
    if (!known) return false;
    return tool == VIEW_REQUESTS_TOOL_CANCEL || day_ok(answered->paid_day);
}

static bool plain_refusal(uint8_t refusal) {
    return refusal == BANK_REFUSAL_BENEFICIARY_GONE || refusal == BANK_REFUSAL_INVOICE_PAID || refusal == BANK_REFUSAL_INVOICE_IN_REQUEST ||
           refusal == BANK_REFUSAL_INVOICE_NOT_PAYABLE || refusal == BANK_REFUSAL_INVOICE_NO_IBAN || refusal == BANK_REFUSAL_LIST_FULL;
}

bool rqm_request_refusal_valid(const bank_answered_requests *answered, core_str_t tail) {
    if (answered->refusal == BANK_REFUSAL_NONE || answered->refusal == BANK_REFUSAL_NOT_VALID) {
        return tail.len == 0u && reason_ok(answered->module_reason);
    }
    if (answered->refusal == BANK_REFUSAL_INVOICE_OTHER_IBAN) {
        return tail.len >= 1u && tail.len <= BANK_IBAN_MAX && answered->iban_len <= BANK_IBAN_MAX;
    }
    return tail.len == 0u && plain_refusal(answered->refusal);
}

bool rqm_close_refusal_valid(const bank_answered_requests *answered) {
    switch (answered->refusal) {
    case BANK_REFUSAL_NONE:
    case BANK_REFUSAL_NOT_VALID: return reason_ok(answered->module_reason);
    case BANK_REFUSAL_REQUEST_PAID: return request_ok(answered->request) && (answered->paid_day == 0 || day_ok(answered->paid_day));
    case BANK_REFUSAL_REQUEST_CANCELLED: return request_ok(answered->request);
    default: return false;
    }
}
