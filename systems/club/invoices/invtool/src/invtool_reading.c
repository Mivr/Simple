#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    uint32_t invoice;
    uint8_t outcome;
    core_str_t reason;
    invtool_values_t values;
} reading_query_t;

static const char *const reading_names[] = {
    "invoice_id",     "outcome",    "reason",         "supplier_name",  "supplier_eik", "supplier_vat_number",
    "iban",           "bic",        "invoice_number", "issue_date",     "tax_event_date", "due_date",
    "net",            "vat",        "gross",          "currency",       "payment_method", "document_kind",
    "paid_on_document", "confidence", "needs_review", "extractors"};

static const char *const outcome_words[] = {"", "", "read", "unreadable", "not an invoice", "skipped"};

static bool outcome_arg(const json_value_t *args, uint8_t *outcome, core_buf_t *text) {
    core_str_t word;
    uint8_t state;
    if (!invtool_required(args, "outcome", text)) return false;
    if (json_get_str(invtool_arg(args, "outcome"), &word)) {
        for (state = INVOICES_READ; state <= INVOICES_SKIPPED; state++) {
            if (!core_str_eq(word, invoices_state_name(state))) continue;
            *outcome = state;
            return true;
        }
    }
    return invtool_fail(text, "outcome: give read, unreadable, not_an_invoice or skipped.");
}

static bool reason_arg(const json_value_t *args, reading_query_t *query, core_buf_t *text) {
    invtool_arg_t given = invtool_arg_text(args, "reason", INVOICES_NOTE_MAX, &query->reason, text);
    if (given == INVTOOL_ARG_BAD) return false;
    if (given == INVTOOL_ARG_GIVEN || query->outcome == INVOICES_READ) return true;
    return invtool_fail(text, "reason: required unless outcome is read.");
}

static bool extractors_arg(const json_value_t *args, invoices_reading_t *reading, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "extractors");
    core_str_t word;
    if (given == NULL) return true;
    if (json_get_str(given, &word) && core_str_eq(word, core_str_from_cstr("local"))) return true;
    if (json_get_str(given, &word) && core_str_eq(word, core_str_from_cstr("local_and_claude"))) {
        reading->flags |= INVOICES_FLAG_CLAUDE;
        return true;
    }
    return invtool_fail(text, "extractors: give local or local_and_claude.");
}

static bool reading_args(const invtool_ctx_t *bound, const json_value_t *args, reading_query_t *query,
                         core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, reading_names, sizeof reading_names / sizeof reading_names[0], text)) return false;
    if (!invtool_required(args, "invoice_id", text)) return false;
    if (invtool_arg_invoice(bound, args, &query->invoice, text) == INVTOOL_ARG_BAD) return false;
    if (!outcome_arg(args, &query->outcome, text) || !reason_arg(args, query, text)) return false;
    if (!invtool_values_parse(args, INVTOOL_FOR_READING, query->outcome == INVOICES_READ, &query->values, text)) {
        return false;
    }
    if (!invtool_confidence_arg(args, query->outcome == INVOICES_READ, &query->values.reading, text)) return false;
    if (!invtool_review_arg(args, query->outcome == INVOICES_READ, &query->values.reading, text)) return false;
    return extractors_arg(args, &query->values.reading, text);
}

static void complete_reading(reading_query_t *query) {
    invoices_reading_t *reading = &query->values.reading;
    invtool_values_lengths(&query->values, INVTOOL_FOR_READING);
    reading->invoice = query->invoice;
    reading->outcome = query->outcome;
    reading->note_len = (uint8_t)query->reason.len;
    if (query->outcome == INVOICES_READ && reading->kind == 0) reading->kind = INVOICES_KIND_INVOICE;
}

static void put_recorded(core_buf_t *text, invtool_ctx_t *ctx, const reading_query_t *query, bool answered) {
    invtool_sent_t sent = invtool_values_send(ctx, query->invoice, &query->values, query->reason);
    if (answered) {
        invtool_put(text, "Recorded the reading of invoice ");
        invtool_put_u64(text, query->invoice);
        invtool_put(text, ": ");
        invtool_put(text, outcome_words[query->outcome]);
        invtool_put_line(text, ".");
    } else {
        invtool_put_line(text, "Already recorded; nothing changed.");
    }
    invtool_put_invoice_line(text, ctx, query->invoice);
    if (sent.ibans_full) invtool_put_iban_warning(text);
    invtool_put_checks(text, ctx, query->invoice);
    if (answered) invtool_put_warning(text, ctx);
}

static bool put_reading_refusal(core_buf_t *text, invtool_ctx_t *ctx, uint32_t invoice, invtool_result_t result) {
    if (result.outcome == INVTOOL_REFUSED && result.reason == INVOICES_REJECT_PERSON_DECIDED) {
        invtool_put(text, "Refused: a person already corrected or marked invoice ");
        invtool_put_u64(text, invoice);
        return invtool_fail(text, "; a reading is no longer taken. Nothing changed.");
    }
    if (result.outcome == INVTOOL_REFUSED && result.reason == INVOICES_REJECT_ALREADY_READ) {
        invtool_put(text, "Refused: invoice ");
        invtool_put_u64(text, invoice);
        invtool_put(text, " was already read (");
        invtool_put_state(text, ctx, invoice);
        return invtool_fail(text, "); a different reading cannot replace it. A person can correct it with "
                                  "correct_invoice. Nothing changed.");
    }
    return invtool_put_refusal(text, result, "the reading");
}

static bool record_reading(core_buf_t *text, invtool_ctx_t *ctx, reading_query_t *query) {
    invtool_result_t result;
    complete_reading(query);
    result = invtool_submit(ctx, INVOICES_PUT_READING, &query->values.reading, sizeof query->values.reading,
                            INVOICES_READING_SET);
    if (result.outcome != INVTOOL_ANSWERED && result.outcome != INVTOOL_NO_FACT) {
        return put_reading_refusal(text, ctx, query->invoice, result);
    }
    put_recorded(text, ctx, query, result.outcome == INVTOOL_ANSWERED);
    return true;
}

bool invtool_submit_invoice_reading(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    reading_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!reading_args(bound, args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    return invtool_finish(text, is_error, record_reading(text, bound, &query));
}
