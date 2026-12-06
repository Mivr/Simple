#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

static void view_requests_put_ids(rows *builder, const bank_answered_requests *answered) {
    for (uint32_t position = 0; position < answered->invoice_count; position++) {
        if (position > 0u) rows_literal(builder, ", ");
        view_requests_put_number(builder, answered->invoices[position]);
    }
}

static int64_t view_requests_invoices_sum(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    int64_t sum = 0;
    for (uint32_t position = 0; position < answered->invoice_count; position++) {
        sum = bank_lines_sum(sum, money_invoices_gross_cents(subject->invoices, answered->invoices[position]));
    }
    return sum;
}

static void view_requests_put_invoices(rows *builder, const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    int64_t sum = view_requests_invoices_sum(subject);
    if (answered->invoice_count == 0u) return;
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    rows_literal(builder, "Invoices: ");
    view_requests_put_ids(builder, answered);
    rows_literal(builder, " (together ");
    words_put_euro(builder, BANK_LINES_KEY_AMOUNT, sum);
    rows_literal(builder, ").\n");
    if (sum == answered->amount_cents) return;
    rows_literal(builder, "Warning: the invoices add up to ");
    words_put_euro(builder, BANK_LINES_KEY_AMOUNT, sum);
    rows_literal(builder, ", the request is ");
    words_put_euro(builder, BANK_LINES_KEY_AMOUNT, answered->amount_cents);
    rows_literal(builder, ".\n");
}

static const char *view_requests_link_words(uint8_t reason) {
    switch (reason) {
    case INVOICES_REJECT_UNKNOWN: return "the invoice or the request is not known";
    case INVOICES_REJECT_NOT_PAYABLE: return "it is not a read invoice that can be paid";
    case INVOICES_REJECT_UNUSABLE: return "the request cannot take it";
    case INVOICES_REJECT_ALREADY_LINKED: return "it is already linked to another payment";
    case INVOICES_REJECT_TEXTS_FULL: return "there is no room left for its texts";
    default: return "the link is not valid";
    }
}

static void view_requests_put_warnings(rows *builder, const bank_answered_requests *answered) {
    for (uint32_t position = 0; position < answered->invoice_count; position++) {
        if (answered->link_reasons[position] == 0u) continue;
        rows_begin(builder, BANK_LINES_SHAPE_LINE);
        rows_literal(builder, "Warning: invoice ");
        view_requests_put_number(builder, answered->invoices[position]);
        rows_literal(builder, " was not linked: ");
        rows_literal(builder, view_requests_link_words(answered->link_reasons[position]));
        rows_literal(builder, ".\n");
    }
}

void view_requests_fill_requested(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    const bank_answered_requests *answered = held->answered;
    view_requests_pay pay = {.iban = {answered->iban, answered->iban_len}, .reason = held->text, .cents = answered->amount_cents};
    rows_begin(builder, BANK_LINES_SHAPE_HEAD);
    rows_literal(builder, "Requested payment ");
    view_requests_put_number(builder, answered->request);
    rows_literal(builder, "; not paid yet. Pay it in the Viva app:\n");
    view_requests_put_pay_block(builder, held, &pay);
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    rows_literal(builder, "Due ");
    words_put_date(builder, BANK_LINES_KEY_DATE, answered->due_day);
    rows_literal(builder, ".\n");
    view_requests_put_invoices(builder, held);
    view_requests_put_warnings(builder, answered);
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    rows_literal(builder, "When it is paid, call mark_payment_paid with request_id ");
    view_requests_put_number(builder, answered->request);
    rows_literal(builder, ".\n");
}

void view_requests_fill_marked(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    rows_begin(builder, BANK_LINES_SHAPE_HEAD);
    rows_literal(builder, "Marked request ");
    view_requests_put_number(builder, held->answered->request);
    rows_literal(builder, " paid on ");
    words_put_date(builder, BANK_LINES_KEY_DATE, held->answered->paid_day);
    rows_literal(builder, ".\n");
    view_requests_put_request_line(builder, held, money_bank_request_of(held->bank, held->answered->request));
}

void view_requests_fill_cancelled(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    rows_begin(builder, BANK_LINES_SHAPE_HEAD);
    rows_literal(builder, "Cancelled request ");
    view_requests_put_number(builder, held->answered->request);
    rows_literal(builder, ".\n");
    view_requests_put_request_line(builder, held, money_bank_request_of(held->bank, held->answered->request));
}
