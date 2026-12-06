#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"
#include "systems/money/bank/view_requests/tests/view_requests_model.h"

static void not_valid(const char *what, uint8_t reason) {
    model_put("Refused: the ");
    model_put(what);
    model_put(" is not valid (reason ");
    model_u64(reason);
    model_put("); nothing changed.\n");
}

static void other_iban(const bank_answered_requests *answered, core_str_t tail) {
    model_put("Refused: invoice ");
    model_u64(answered->invoice);
    model_put(" names IBAN ");
    model_put_bytes(tail.ptr, tail.len);
    model_put(", not ");
    model_put_bytes(answered->iban, answered->iban_len);
    model_put("; nothing changed.\n");
}

static void invoice_refusal(const bank_answered_requests *answered, core_str_t tail) {
    if (answered->refusal == BANK_REFUSAL_INVOICE_OTHER_IBAN) {
        other_iban(answered, tail);
        return;
    }
    model_put("Refused: invoice ");
    model_u64(answered->invoice);
    if (answered->refusal == BANK_REFUSAL_INVOICE_IN_REQUEST) {
        model_put(" is already in payment request ");
        model_u64(answered->other_request);
        model_put("; nothing changed.\n");
    } else if (answered->refusal == BANK_REFUSAL_INVOICE_PAID) {
        model_put(" is already paid; nothing changed.\n");
    } else if (answered->refusal == BANK_REFUSAL_INVOICE_NO_IBAN) {
        model_put(" has no valid IBAN; correct it with correct_invoice first. Nothing changed.\n");
    } else {
        model_put(" is not a read invoice that can be paid (not read yet, not an invoice, or a credit note); nothing changed.\n");
    }
}

void rqm_request_refused(const bank_answered_requests *answered, core_str_t tail) {
    uint8_t refusal = answered->refusal;
    if (refusal == BANK_REFUSAL_BENEFICIARY_GONE) {
        model_put("Refused: beneficiary ");
        char shown[48];
        model_put_bytes(shown, wallet_id_to_text(answered->account, shown, sizeof shown));
        model_put(" is no longer saved in the Viva app; nothing changed.\n");
    } else if (refusal >= BANK_REFUSAL_INVOICE_PAID && refusal <= BANK_REFUSAL_INVOICE_OTHER_IBAN) {
        invoice_refusal(answered, tail);
    } else if (refusal == BANK_REFUSAL_LIST_FULL || answered->module_reason == BANK_PAYREQ_REJECT_FULL) {
        model_put("Refused: the list of payment requests is full (2048); nothing changed.\n");
    } else {
        not_valid("request", answered->module_reason);
    }
}

static void already(uint32_t request, bool paid, int64_t day) {
    model_put("Refused: request ");
    model_u64(request);
    model_put(" is already ");
    if (paid) {
        model_put("paid on ");
        model_date(day);
    } else {
        model_put("cancelled");
    }
    model_put("; nothing changed.\n");
}

static bool from_record(const rqm_state *state, const bank_answered_requests *answered) {
    const money_bank_request *record;
    if (answered->refusal != BANK_REFUSAL_NONE || answered->module_reason != BANK_PAYREQ_REJECT_NOT_REQUESTED) return false;
    if (answered->request == 0u || answered->request > state->bank->n_requests) return false;
    record = &state->bank->request[answered->request - 1u];
    if (record->status == MONEY_BANK_REQUESTED) return false;
    already(answered->request, record->status == MONEY_BANK_PAID, record->paid_day);
    return true;
}

void rqm_close_refused(const rqm_state *state, const bank_answered_requests *answered) {
    if (answered->refusal == BANK_REFUSAL_REQUEST_PAID) already(answered->request, true, answered->paid_day);
    else if (answered->refusal == BANK_REFUSAL_REQUEST_CANCELLED) already(answered->request, false, 0);
    else if (!from_record(state, answered)) not_valid("change", answered->module_reason);
}
