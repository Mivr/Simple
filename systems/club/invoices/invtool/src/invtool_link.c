#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    uint32_t invoice;
    uint32_t entry;
    core_str_t note;
} link_query_t;

static const char *const link_names[] = {"invoice_id", "cash_entry_id", "paid_elsewhere"};

static bool entry_arg(const invtool_ctx_t *bound, const json_value_t *args, uint32_t *entry, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "cash_entry_id");
    uint64_t number = 0;
    if (given == NULL) return true;
    if (!invtool_whole(given, LEDGER_ENTRIES_CAP, &number) || number == 0) {
        invtool_put(text, "cash_entry_id: give a whole number from 1 to ");
        invtool_put_u64(text, LEDGER_ENTRIES_CAP);
        return invtool_fail(text, ".");
    }
    *entry = (uint32_t)number;
    if (bound == NULL || ledger_entry(bound->ledger, *entry) != NULL) return true;
    invtool_put(text, "cash_entry_id: no entry ");
    invtool_put_u64(text, number);
    return invtool_fail(text, " in the cash ledger.");
}

static bool link_args(const invtool_ctx_t *bound, const json_value_t *args, link_query_t *query, core_buf_t *text) {
    invtool_arg_t note;
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, link_names, sizeof link_names / sizeof link_names[0], text)) return false;
    if (!invtool_required(args, "invoice_id", text)) return false;
    if (invtool_arg_invoice(bound, args, &query->invoice, text) == INVTOOL_ARG_BAD) return false;
    if (!entry_arg(bound, args, &query->entry, text)) return false;
    note = invtool_arg_text(args, "paid_elsewhere", INVOICES_NOTE_MAX, &query->note, text);
    if (note == INVTOOL_ARG_BAD) return false;
    if ((query->entry != 0) != (note == INVTOOL_ARG_GIVEN)) return true;
    return invtool_fail(text, "give either cash_entry_id or paid_elsewhere.");
}

static void put_entry_check(core_buf_t *text, invtool_ctx_t *ctx, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    size_t linked = invoices_of_ledger_entry(ctx->invoices, entry, ctx->ids, INVOICES_CAP);
    int64_t sum = invtool_linked_euro(ctx, linked);
    invtool_put_cash_entry(text, ctx, entry, false);
    if (record == NULL || sum == record->amount_cents) return;
    invtool_put(text, "Warning: cash entry ");
    invtool_put_u64(text, entry);
    invtool_put(text, " is ");
    invtool_put_euro(text, record->amount_cents);
    invtool_put(text, " but the invoices linked to it come to ");
    invtool_put_euro(text, sum);
    invtool_put_line(text, ".");
}

static void put_linked(core_buf_t *text, invtool_ctx_t *ctx, const link_query_t *query, bool answered) {
    bool note_complete = !answered || query->note.len == 0 ||
                         invtool_send_text(ctx, query->invoice, INVOICES_FIELD_PERSON_NOTE, query->note, false) ==
                             INVTOOL_SENT;
    if (!answered) {
        invtool_put_line(text, "Already linked; nothing changed.");
    } else if (query->entry != 0) {
        invtool_put(text, "Linked invoice ");
        invtool_put_u64(text, query->invoice);
        invtool_put(text, " to cash entry ");
        invtool_put_u64(text, query->entry);
        invtool_put_line(text, ": paid in cash.");
    } else {
        invtool_put(text, "Marked invoice ");
        invtool_put_u64(text, query->invoice);
        invtool_put_line(text, " as paid elsewhere.");
    }
    invtool_put_invoice_line(text, ctx, query->invoice);
    if (query->entry != 0) put_entry_check(text, ctx, query->entry);
    if (!note_complete) invtool_put_line(text, "Warning: the note was not recorded completely.");
    if (answered) invtool_put_warning(text, ctx);
}

static void put_not_payable(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    bool read = invoices_state(ctx->invoices, invoice) == INVOICES_READ;
    invtool_put(text, "Refused: invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, " is not a read invoice that can be paid (");
    if (read && record->kind == INVOICES_KIND_CREDIT_NOTE) {
        invtool_put(text, "a credit note");
    } else {
        invtool_put_state(text, ctx, invoice);
    }
    invtool_put_line(text, "); nothing changed.");
}

static bool put_link_refusal(core_buf_t *text, const invtool_ctx_t *ctx, const link_query_t *query,
                             invtool_result_t result) {
    uint8_t reason = result.outcome == INVTOOL_REFUSED ? result.reason : 0;
    if (reason == INVOICES_REJECT_NOT_PAYABLE) {
        put_not_payable(text, ctx, query->invoice);
    } else if (reason == INVOICES_REJECT_UNUSABLE) {
        invtool_put(text, "Refused: cash entry ");
        invtool_put_u64(text, query->entry);
        invtool_put_line(text, " is voided or is not cash taken out; nothing changed.");
    } else if (reason == INVOICES_REJECT_ALREADY_LINKED) {
        invtool_put(text, "Refused: invoice ");
        invtool_put_u64(text, query->invoice);
        invtool_put(text, " is already ");
        invtool_put_pay(text, ctx, query->invoice);
        invtool_put_line(text, "; unlink it first with unlink_invoice_payment. Nothing changed.");
    } else {
        return invtool_put_refusal(text, result, "the link");
    }
    return false;
}

static bool link(core_buf_t *text, invtool_ctx_t *ctx, const link_query_t *query) {
    invoices_payment_t payment;
    invtool_result_t result;
    memset(&payment, 0, sizeof payment);
    payment.invoice = query->invoice;
    payment.reference = query->entry;
    payment.person = ctx->env.call->person;
    payment.paid_by = query->entry != 0 ? INVOICES_PAID_BY_LEDGER : INVOICES_PAID_ELSEWHERE;
    payment.note_len = (uint8_t)query->note.len;
    payment.decided_utc = ctx->env.call->now_utc;
    result = invtool_submit(ctx, INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
    if (result.outcome != INVTOOL_ANSWERED && result.outcome != INVTOOL_NO_FACT) {
        return put_link_refusal(text, ctx, query, result);
    }
    put_linked(text, ctx, query, result.outcome == INVTOOL_ANSWERED);
    return true;
}

bool invtool_link_invoice_payment(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    link_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!link_args(bound, args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    return invtool_finish(text, is_error, link(text, bound, &query));
}
