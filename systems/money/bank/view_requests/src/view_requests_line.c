#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

core_str_t view_requests_iban_of(const money_bank_request *record) {
    size_t length = record->iban_len > BANK_IBAN_MAX ? (size_t)BANK_IBAN_MAX : (size_t)record->iban_len;
    return (core_str_t){record->iban, length};
}

void view_requests_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, BANK_LINES_KEY_NUMBER, value);
}

core_str_t view_requests_reason_of(const view_requests_subject *subject, uint32_t request) {
    if (payreq_reason_missing(subject->reasons, subject->bank, request)) return (core_str_t){NULL, 0};
    return payreq_reason_of(subject->reasons, subject->bank, request);
}

static void view_requests_put_person(rows *builder, const view_requests_subject *subject, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        rows_literal(builder, "nobody");
        return;
    }
    name = money_venue_person_name(subject->venue, person);
    if (name.len > 0u) {
        rows_text(builder, BANK_LINES_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    view_requests_put_number(builder, person);
}

static void view_requests_put_closed(rows *builder, const view_requests_subject *subject, const money_bank_request *record) {
    view_requests_put_person(builder, subject, record->closed_by);
    rows_literal(builder, " ");
    words_put_time(builder, BANK_LINES_KEY_TIME, bank_lines_clamped_moment(record->closed_utc), BANK_LINES_UTC_OFFSET_S);
    rows_literal(builder, ")");
}

void view_requests_put_state(rows *builder, const view_requests_subject *subject, const money_bank_request *record) {
    if (record->status == MONEY_BANK_PAID) {
        rows_literal(builder, "paid ");
        words_put_date(builder, BANK_LINES_KEY_DATE, record->paid_day);
        rows_literal(builder, " (marked by ");
        view_requests_put_closed(builder, subject, record);
    } else if (record->status == MONEY_BANK_REQUESTED) {
        rows_literal(builder, subject->today > record->due_day ? "open, OVERDUE" : "open");
    } else {
        rows_literal(builder, "cancelled (by ");
        view_requests_put_closed(builder, subject, record);
    }
}

static void view_requests_put_payee(rows *builder, const wallet_payee *payee) {
    core_str_t friendly = wallet_payee_friendly(payee);
    core_str_t name = wallet_payee_name(payee);
    if (friendly.len == 0u && name.len == 0u) {
        rows_literal(builder, "(no name)");
        return;
    }
    rows_text(builder, BANK_LINES_KEY_NAME, friendly.len > 0u ? friendly : name);
    if (friendly.len == 0u || name.len == 0u || core_str_eq(friendly, name)) return;
    rows_literal(builder, " (saved as ");
    rows_text(builder, BANK_LINES_KEY_NAME, name);
    rows_literal(builder, ")");
}

static void view_requests_put_beneficiary(rows *builder, const view_requests_subject *subject, core_str_t iban) {
    const wallet_payee *payee = wallet_payee_by_iban(subject->wallet, iban);
    if (payee == NULL) {
        rows_literal(builder, "not saved in Viva");
        return;
    }
    view_requests_put_payee(builder, payee);
}

static void view_requests_put_reason(rows *builder, const view_requests_subject *subject, uint32_t request) {
    core_str_t reason = view_requests_reason_of(subject, request);
    rows_literal(builder, " | reason: ");
    if (reason.len == 0u) {
        rows_literal(builder, "(reason incomplete)");
        return;
    }
    rows_text(builder, BANK_LINES_KEY_NOTE, reason);
}

static void view_requests_put_linked(rows *builder, const view_requests_subject *subject, uint32_t request) {
    uint32_t ids[BANK_INVOICES_MAX];
    size_t count = money_invoices_of_request(subject->invoices, request, ids, BANK_INVOICES_MAX);
    if (count > BANK_INVOICES_MAX) count = BANK_INVOICES_MAX;
    if (count == 0u) return;
    rows_literal(builder, " | invoices ");
    for (size_t position = 0; position < count; position++) {
        if (position > 0u) rows_literal(builder, ", ");
        view_requests_put_number(builder, ids[position]);
    }
}

static void view_requests_put_line_head(rows *builder, const view_requests_subject *subject, const money_bank_request *record,
                                        core_str_t iban) {
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    rows_literal(builder, "Request ");
    view_requests_put_number(builder, record->request);
    rows_literal(builder, " | ");
    view_requests_put_state(builder, subject, record);
    rows_literal(builder, " | ");
    words_put_euro(builder, BANK_LINES_KEY_AMOUNT, record->amount_cents);
    rows_literal(builder, " | ");
    view_requests_put_beneficiary(builder, subject, iban);
    rows_literal(builder, " | IBAN ");
    rows_text(builder, BANK_LINES_KEY_IBAN, iban);
}

void view_requests_put_request_line(rows *builder, const view_requests_subject *subject, const money_bank_request *record) {
    view_requests_put_line_head(builder, subject, record, view_requests_iban_of(record));
    rows_literal(builder, " | due ");
    words_put_date(builder, BANK_LINES_KEY_DATE, record->due_day);
    view_requests_put_reason(builder, subject, record->request);
    view_requests_put_linked(builder, subject, record->request);
    rows_literal(builder, " | by ");
    view_requests_put_person(builder, subject, record->requested_by);
    rows_literal(builder, " ");
    words_put_time(builder, BANK_LINES_KEY_TIME, bank_lines_clamped_moment(record->requested_utc), BANK_LINES_UTC_OFFSET_S);
    rows_literal(builder, "\n");
}

static void view_requests_put_block_beneficiary(rows *builder, const view_requests_subject *subject, core_str_t iban) {
    const wallet_payee *payee = wallet_payee_by_iban(subject->wallet, iban);
    if (payee == NULL) {
        rows_literal(builder, "  Beneficiary: not saved in the Viva app; add IBAN ");
        rows_text(builder, BANK_LINES_KEY_IBAN, iban);
        rows_literal(builder, " as a new beneficiary there first.\n");
        return;
    }
    rows_literal(builder, "  Beneficiary: ");
    view_requests_put_payee(builder, payee);
    rows_literal(builder, ", IBAN ");
    rows_text(builder, BANK_LINES_KEY_IBAN, iban);
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != 0) rows_literal(builder, " (archived in the app; restore it there first)");
    rows_literal(builder, "\n");
}

void view_requests_put_pay_block(rows *builder, const view_requests_subject *subject, const view_requests_pay *pay) {
    rows_begin(builder, BANK_LINES_SHAPE_LINE);
    view_requests_put_block_beneficiary(builder, subject, pay->iban);
    rows_literal(builder, "  Amount: ");
    words_put_euro(builder, BANK_LINES_KEY_AMOUNT, pay->cents);
    rows_literal(builder, "\n  Reason: ");
    if (pay->reason.len == 0u) {
        rows_literal(builder, "(reason incomplete)\n");
        return;
    }
    rows_text(builder, BANK_LINES_KEY_NOTE, pay->reason);
    rows_literal(builder, "\n");
}
