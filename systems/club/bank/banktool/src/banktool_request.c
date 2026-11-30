#include <string.h>

#include "systems/club/bank/banktool/src/banktool_internal.h"

static core_str_t request_iban(const banktool_request_t *query) {
    core_str_t iban = {query->request.iban, query->request.iban_len};
    return iban;
}

static bool refuse_invoice(core_buf_t *text, uint32_t invoice, const char *why) {
    banktool_put(text, "Refused: invoice ");
    banktool_put_u64(text, invoice);
    return banktool_fail(text, why);
}

static bool payable(const banktool_run_t *run, uint32_t invoice, core_buf_t *text) {
    uint8_t state = invoices_pay_state(run->invoices, run->ledger, &run->ctx->invoice_requests, invoice);
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    if (state == INVOICES_PAY_UNPAID) return true;
    if (state == INVOICES_PAY_PAID) return refuse_invoice(text, invoice, " is already paid; nothing changed.");
    if (state != INVOICES_PAY_REQUESTED || record == NULL) {
        return refuse_invoice(text, invoice, " is not a read invoice that can be paid (not read yet, not an invoice, "
                                             "or a credit note); nothing changed.");
    }
    banktool_put(text, "Refused: invoice ");
    banktool_put_u64(text, invoice);
    banktool_put(text, " is already in payment request ");
    banktool_put_u64(text, record->paid_ref);
    return banktool_fail(text, "; nothing changed.");
}

static bool same_iban(const banktool_run_t *run, uint32_t invoice, core_str_t iban, core_buf_t *text) {
    core_str_t named = invoices_iban(run->invoices, invoice);
    if (named.len == 0) {
        return refuse_invoice(text, invoice, " has no valid IBAN; correct it with correct_invoice first. Nothing "
                                             "changed.");
    }
    if (core_str_eq(named, iban)) return true;
    banktool_put(text, "Refused: invoice ");
    banktool_put_u64(text, invoice);
    banktool_put(text, " names IBAN ");
    banktool_put_str(text, named);
    banktool_put(text, ", not ");
    banktool_put_str(text, iban);
    return banktool_fail(text, "; nothing changed.");
}

static bool payee_kept(const banktool_request_t *query, core_buf_t *text) {
    if (query->payee == NULL || (query->payee->flags & WALLET_BENEFICIARY_GONE) == 0) return true;
    banktool_put(text, "Refused: beneficiary ");
    banktool_put_account(text, query->payee->account);
    return banktool_fail(text, " is no longer saved in the Viva app; nothing changed.");
}

static bool request_allowed(const banktool_run_t *run, const banktool_request_t *query, core_buf_t *text) {
    size_t position;
    if (!payee_kept(query, text)) return false;
    for (position = 0; position < query->n_invoices; position++) {
        if (!payable(run, run->ctx->invoices[position], text)) return false;
    }
    for (position = 0; position < query->n_invoices; position++) {
        if (!same_iban(run, run->ctx->invoices[position], request_iban(query), text)) return false;
    }
    if (!payreq_full(run->payreq)) return true;
    return banktool_fail(text, "Refused: the list of payment requests is full (2048); nothing changed.");
}

static bool request_refused(core_buf_t *text, banktool_result_t result) {
    if (result.outcome != BANKTOOL_REFUSED) {
        return banktool_fail(text, "Not requested: the change could not be recorded.");
    }
    if (result.reason == PAYREQ_REJECT_FULL) {
        return banktool_fail(text, "Refused: the list of payment requests is full (2048); nothing changed.");
    }
    banktool_put(text, "Refused: the request is not valid (reason ");
    banktool_put_u64(text, result.reason);
    return banktool_fail(text, "); nothing changed.");
}

static banktool_result_t submit_request(banktool_run_t *run, banktool_request_t *query, uint32_t *request) {
    payreq_request_t added;
    banktool_result_t result;
    query->request.requested_by = run->ctx->env.call->person;
    query->request.requested_utc = run->now_utc;
    result = banktool_submit(run->ctx, PAYREQ_REQUEST, &query->request, sizeof query->request, PAYREQ_ADDED);
    *request = 0;
    if (result.outcome != BANKTOOL_ANSWERED) return result;
    if (ev_get(&run->ctx->facts[result.fact], banktool_row(PAYREQ_ADDED), &added, sizeof added)) {
        *request = added.request;
    }
    if (*request == 0) result.outcome = BANKTOOL_NOT_RECORDED;
    return result;
}

static const char *link_words(banktool_result_t result) {
    if (result.outcome == BANKTOOL_NOT_RECORDED) return "the change could not be recorded";
    switch (result.reason) {
    case INVOICES_REJECT_UNKNOWN:
        return "the invoice or the request is not known";
    case INVOICES_REJECT_NOT_PAYABLE:
        return "it is not a read invoice that can be paid";
    case INVOICES_REJECT_UNUSABLE:
        return "the request cannot take it";
    case INVOICES_REJECT_ALREADY_LINKED:
        return "it is already linked to another payment";
    case INVOICES_REJECT_TEXTS_FULL:
        return "there is no room left for its texts";
    default:
        return "the link is not valid";
    }
}

static void link_invoice(banktool_run_t *run, uint32_t request, uint32_t invoice, core_buf_t *text) {
    invoices_payment_t payment;
    banktool_result_t result;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = request;
    payment.person = run->ctx->env.call->person;
    payment.paid_by = INVOICES_PAID_BY_REQUEST;
    payment.decided_utc = run->now_utc;
    result = banktool_submit(run->ctx, INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
    if (result.outcome == BANKTOOL_ANSWERED || result.outcome == BANKTOOL_NO_FACT) return;
    banktool_put(text, "Warning: invoice ");
    banktool_put_u64(text, invoice);
    banktool_put(text, " was not linked: ");
    banktool_put(text, link_words(result));
    banktool_put_line(text, ".");
}

static int64_t invoices_sum(const banktool_run_t *run, size_t count) {
    int64_t sum = 0;
    size_t position;
    for (position = 0; position < count; position++) sum += invoices_gross_cents(run->invoices, run->ctx->invoices[position]);
    return sum;
}

static void put_invoices(core_buf_t *text, const banktool_run_t *run, const banktool_request_t *query) {
    int64_t sum = invoices_sum(run, query->n_invoices);
    if (query->n_invoices == 0) return;
    banktool_put(text, "Invoices: ");
    banktool_put_ids(text, run->ctx->invoices, query->n_invoices);
    banktool_put(text, " (together ");
    banktool_put_cents(text, sum);
    banktool_put_line(text, ").");
    if (sum == query->request.amount_cents) return;
    banktool_put(text, "Warning: the invoices add up to ");
    banktool_put_cents(text, sum);
    banktool_put(text, ", the request is ");
    banktool_put_cents(text, query->request.amount_cents);
    banktool_put_line(text, ".");
}

static void put_requested(core_buf_t *text, const banktool_run_t *run, const banktool_request_t *query,
                          uint32_t request) {
    core_str_t reason = {run->ctx->reason, query->request.reason_len};
    banktool_put(text, "Requested payment ");
    banktool_put_u64(text, request);
    banktool_put_line(text, "; not paid yet. Pay it in the Viva app:");
    banktool_put_pay_block(text, run, request_iban(query), query->request.amount_cents, reason);
    banktool_put(text, "Due ");
    banktool_put_date(text, query->request.due_day);
    banktool_put_line(text, ".");
    put_invoices(text, run, query);
}

static void put_last(core_buf_t *text, uint32_t request, bool reason_complete) {
    if (!reason_complete) {
        banktool_put_line(text, "Warning: the reason was not recorded completely; cancel this request and request it "
                                "again.");
    }
    banktool_put(text, "When it is paid, call mark_payment_paid with request_id ");
    banktool_put_u64(text, request);
    banktool_put_line(text, ".");
}

bool banktool_request_payment(banktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    banktool_request_t query;
    banktool_result_t result;
    core_str_t reason;
    uint32_t request = 0;
    bool reason_complete;
    size_t position;
    if (!banktool_request_args(run, args, &query, text) || !request_allowed(run, &query, text)) return false;
    result = submit_request(run, &query, &request);
    if (result.outcome != BANKTOOL_ANSWERED) return request_refused(text, result);
    reason = (core_str_t){run->ctx->reason, query.request.reason_len};
    reason_complete = banktool_send_reason(run->ctx, request, reason);
    put_requested(text, run, &query, request);
    for (position = 0; position < query.n_invoices; position++) link_invoice(run, request, run->ctx->invoices[position], text);
    put_last(text, request, reason_complete);
    return true;
}
