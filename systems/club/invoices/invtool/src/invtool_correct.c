#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    uint32_t invoice;
    invtool_values_t values;
} correct_query_t;

static const char *const correct_names[] = {
    "invoice_id",   "supplier_name",  "supplier_eik", "supplier_vat_number", "iban",           "bic",
    "invoice_number", "issue_date",   "tax_event_date", "due_date",          "net",            "vat",
    "gross",        "currency",       "payment_method", "document_kind",     "paid_on_document"};

static bool correct_args(const invtool_ctx_t *bound, const json_value_t *args, correct_query_t *query,
                         core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, correct_names, sizeof correct_names / sizeof correct_names[0], text)) return false;
    if (!invtool_required(args, "invoice_id", text)) return false;
    if (invtool_arg_invoice(bound, args, &query->invoice, text) == INVTOOL_ARG_BAD) return false;
    if (!invtool_values_parse(args, INVTOOL_FOR_CORRECTION, true, &query->values, text)) return false;
    if (query->values.given != 0) return true;
    return invtool_fail(text, "give at least one field to correct.");
}

static void complete_correction(const invtool_ctx_t *ctx, correct_query_t *query) {
    invoices_reading_t *reading = &query->values.reading;
    invtool_values_lengths(&query->values, INVTOOL_FOR_CORRECTION);
    reading->invoice = query->invoice;
    reading->person = ctx->env.call->person;
    reading->decided_utc = ctx->env.call->now_utc;
}

static void put_first_line(core_buf_t *text, const correct_query_t *query, bool answered, bool was_marked) {
    if (!answered) {
        invtool_put(text, "Nothing to correct: invoice ");
        invtool_put_u64(text, query->invoice);
        invtool_put_line(text, " already has these values.");
        return;
    }
    invtool_put(text, "Corrected invoice ");
    invtool_put_u64(text, query->invoice);
    invtool_put(text, ": ");
    invtool_put_field_names(text, query->values.given);
    invtool_put_line(text, was_marked ? ". It was marked not an invoice; it is an invoice again." : ".");
}

static void put_corrected(core_buf_t *text, invtool_ctx_t *ctx, const correct_query_t *query, bool answered,
                          bool was_marked) {
    core_str_t no_note = {NULL, 0};
    invtool_sent_t sent = invtool_values_send(ctx, query->invoice, &query->values, no_note);
    put_first_line(text, query, answered, was_marked);
    invtool_put_invoice_line(text, ctx, query->invoice);
    if (sent.ibans_full) invtool_put_iban_warning(text);
    invtool_put_checks(text, ctx, query->invoice);
    if (answered) invtool_put_warning(text, ctx);
}

static bool put_correct_refusal(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, invtool_result_t result) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    if (result.outcome != INVTOOL_REFUSED || result.reason != INVOICES_REJECT_REQUEST_ACTIVE) {
        return invtool_put_refusal(text, result, "the correction");
    }
    invtool_put(text, "Refused: invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, " is in payment request ");
    invtool_put_u64(text, record->paid_ref);
    invtool_put(text, " (");
    invtool_put_request_word(text, invtool_request_status(ctx, record->paid_ref));
    return invtool_fail(text, "); its supplier EIK, IBAN, gross, currency and kind cannot change while it stands. "
                              "Nothing changed.");
}

static bool correct(core_buf_t *text, invtool_ctx_t *ctx, correct_query_t *query) {
    bool was_marked = invoices_record(ctx->invoices, query->invoice)->verdict == INVOICES_VERDICT_NOT_INVOICE;
    invtool_result_t result;
    complete_correction(ctx, query);
    result = invtool_submit(ctx, INVOICES_CORRECT, &query->values.reading, sizeof query->values.reading,
                            INVOICES_CORRECTED);
    if (result.outcome != INVTOOL_ANSWERED && result.outcome != INVTOOL_NO_FACT) {
        return put_correct_refusal(text, ctx, query->invoice, result);
    }
    put_corrected(text, ctx, query, result.outcome == INVTOOL_ANSWERED, was_marked);
    return true;
}

bool invtool_correct_invoice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    correct_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!correct_args(bound, args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    return invtool_finish(text, is_error, correct(text, bound, &query));
}
