#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

enum { VIEW_REQUESTS_ACCOUNT_BYTES = 40 };

static void view_requests_put_account(rows *builder, const uint8_t account[BANK_ID_BYTES]) {
    char shown[VIEW_REQUESTS_ACCOUNT_BYTES];
    size_t length = wallet_id_to_text(account, shown, sizeof shown);
    rows_text(builder, BANK_LINES_KEY_ID, (core_str_t){shown, length});
}

static void view_requests_refuse_invoice(rows *builder, uint32_t invoice) {
    rows_literal(builder, "Refused: invoice ");
    view_requests_put_number(builder, invoice);
}

static void view_requests_put_not_valid(rows *builder, const char *what, uint8_t reason) {
    rows_literal(builder, "Refused: the ");
    rows_literal(builder, what);
    rows_literal(builder, " is not valid (reason ");
    view_requests_put_number(builder, reason);
    rows_literal(builder, "); nothing changed.\n");
}

static void view_requests_put_other_iban(rows *builder, const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    core_str_t asked = {answered->iban, answered->iban_len};
    view_requests_refuse_invoice(builder, answered->invoice);
    rows_literal(builder, " names IBAN ");
    rows_text(builder, BANK_LINES_KEY_IBAN, subject->text);
    rows_literal(builder, ", not ");
    rows_text(builder, BANK_LINES_KEY_IBAN, asked);
    rows_literal(builder, "; nothing changed.\n");
}

static const char *view_requests_invoice_words(uint8_t refusal) {
    switch (refusal) {
    case BANK_REFUSAL_INVOICE_PAID: return " is already paid; nothing changed.\n";
    case BANK_REFUSAL_INVOICE_NO_IBAN: return " has no valid IBAN; correct it with correct_invoice first. Nothing changed.\n";
    default:
        return " is not a read invoice that can be paid (not read yet, not an invoice, or a credit note); nothing changed.\n";
    }
}

static void view_requests_put_invoice_refusal(rows *builder, const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    if (answered->refusal == BANK_REFUSAL_INVOICE_OTHER_IBAN) {
        view_requests_put_other_iban(builder, subject);
        return;
    }
    view_requests_refuse_invoice(builder, answered->invoice);
    if (answered->refusal != BANK_REFUSAL_INVOICE_IN_REQUEST) {
        rows_literal(builder, view_requests_invoice_words(answered->refusal));
        return;
    }
    rows_literal(builder, " is already in payment request ");
    view_requests_put_number(builder, answered->other_request);
    rows_literal(builder, "; nothing changed.\n");
}

static bool view_requests_invoice_refusal(uint8_t refusal) {
    return refusal >= BANK_REFUSAL_INVOICE_PAID && refusal <= BANK_REFUSAL_INVOICE_OTHER_IBAN;
}

void view_requests_fill_request_refused(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    const bank_answered_requests *answered = held->answered;
    rows_begin(builder, BANK_LINES_SHAPE_TEXT);
    if (answered->refusal == BANK_REFUSAL_BENEFICIARY_GONE) {
        rows_literal(builder, "Refused: beneficiary ");
        view_requests_put_account(builder, answered->account);
        rows_literal(builder, " is no longer saved in the Viva app; nothing changed.\n");
    } else if (view_requests_invoice_refusal(answered->refusal)) {
        view_requests_put_invoice_refusal(builder, held);
    } else if (answered->refusal == BANK_REFUSAL_LIST_FULL || answered->module_reason == BANK_PAYREQ_REJECT_FULL) {
        rows_literal(builder, "Refused: the list of payment requests is full (2048); nothing changed.\n");
    } else {
        view_requests_put_not_valid(builder, "request", answered->module_reason);
    }
}

static void view_requests_put_closed_refusal(rows *builder, uint32_t request, bool paid, int64_t day) {
    rows_literal(builder, "Refused: request ");
    view_requests_put_number(builder, request);
    rows_literal(builder, " is already ");
    if (paid) {
        rows_literal(builder, "paid on ");
        bank_lines_put_date(builder, day);
    } else {
        rows_literal(builder, "cancelled");
    }
    rows_literal(builder, "; nothing changed.\n");
}

static bool view_requests_put_closed_record(rows *builder, const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    const money_bank_request *record = money_bank_request_of(subject->bank, answered->request);
    if (answered->refusal != BANK_REFUSAL_NONE || answered->module_reason != BANK_PAYREQ_REJECT_NOT_REQUESTED) return false;
    if (record == NULL || record->status == MONEY_BANK_REQUESTED) return false;
    view_requests_put_closed_refusal(builder, answered->request, record->status == MONEY_BANK_PAID, record->paid_day);
    return true;
}

void view_requests_fill_close_refused(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    const bank_answered_requests *answered = held->answered;
    rows_begin(builder, BANK_LINES_SHAPE_TEXT);
    if (answered->refusal == BANK_REFUSAL_REQUEST_PAID) {
        view_requests_put_closed_refusal(builder, answered->request, true, answered->paid_day);
    } else if (answered->refusal == BANK_REFUSAL_REQUEST_CANCELLED) {
        view_requests_put_closed_refusal(builder, answered->request, false, 0);
    } else if (!view_requests_put_closed_record(builder, held)) {
        view_requests_put_not_valid(builder, "change", answered->module_reason);
    }
}
