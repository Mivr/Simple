#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    uint32_t invoice;
    core_str_t reason;
} mark_query_t;

static const char *const mark_names[] = {"invoice_id", "reason"};

static bool mark_args(const invtool_ctx_t *bound, const json_value_t *args, mark_query_t *query, core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, mark_names, sizeof mark_names / sizeof mark_names[0], text)) return false;
    if (!invtool_required(args, "invoice_id", text)) return false;
    if (invtool_arg_invoice(bound, args, &query->invoice, text) == INVTOOL_ARG_BAD) return false;
    if (!invtool_required(args, "reason", text)) return false;
    return invtool_arg_text(args, "reason", INVOICES_NOTE_MAX, &query->reason, text) == INVTOOL_ARG_GIVEN;
}

static bool put_mark_refusal(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, invtool_result_t result) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    uint8_t reason = result.outcome == INVTOOL_REFUSED ? result.reason : 0;
    if (reason != INVOICES_REJECT_ALREADY_MARKED && reason != INVOICES_REJECT_LINKED) {
        return invtool_put_refusal(text, result, "the mark");
    }
    invtool_put(text, "Refused: invoice ");
    invtool_put_u64(text, invoice);
    if (reason == INVOICES_REJECT_LINKED) {
        invtool_put(text, " has a payment link (");
        invtool_put_pay(text, ctx, invoice);
        return invtool_fail(text, "); unlink it first. Nothing changed.");
    }
    invtool_put(text, " is already marked not an invoice (by ");
    invtool_put_person(text, ctx, record->decided_by);
    core_buf_put_char(text, ' ');
    invtool_put_time(text, record->decided_utc);
    invtool_put(text, ": ");
    invtool_put_or(text, invoices_text(ctx->texts, invoice, INVOICES_FIELD_PERSON_NOTE),
                   invoices_text_waiting(ctx->texts, invoice, INVOICES_FIELD_PERSON_NOTE), "");
    return invtool_fail(text, "); nothing changed.");
}

static void put_marked(core_buf_t *text, invtool_ctx_t *ctx, const mark_query_t *query) {
    bool complete = invtool_send_text(ctx, query->invoice, INVOICES_FIELD_PERSON_NOTE, query->reason, false) ==
                    INVTOOL_SENT;
    invtool_put(text, "Marked invoice ");
    invtool_put_u64(text, query->invoice);
    invtool_put_line(text, " as not an invoice.");
    invtool_put_file_line(text, ctx, query->invoice);
    if (!complete) invtool_put_line(text, "Warning: the reason was not recorded completely.");
    invtool_put_warning(text, ctx);
}

static bool mark(core_buf_t *text, invtool_ctx_t *ctx, const mark_query_t *query) {
    invoices_mark_t marking;
    invtool_result_t result;
    memset(&marking, 0, sizeof marking);
    marking.invoice = query->invoice;
    marking.person = ctx->env.call->person;
    marking.decided_utc = ctx->env.call->now_utc;
    marking.verdict = INVOICES_VERDICT_NOT_INVOICE;
    marking.note_len = (uint8_t)query->reason.len;
    result = invtool_submit(ctx, INVOICES_MARK, &marking, sizeof marking, INVOICES_MARKED);
    if (result.outcome != INVTOOL_ANSWERED) return put_mark_refusal(text, ctx, query->invoice, result);
    put_marked(text, ctx, query);
    return true;
}

bool invtool_mark_not_an_invoice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    mark_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!mark_args(bound, args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    return invtool_finish(text, is_error, mark(text, bound, &query));
}
