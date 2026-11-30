#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

static const char *const unlink_names[] = {"invoice_id"};

static bool unlink_args(const invtool_ctx_t *bound, const json_value_t *args, uint32_t *invoice, core_buf_t *text) {
    *invoice = 0;
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, unlink_names, sizeof unlink_names / sizeof unlink_names[0], text)) return false;
    if (!invtool_required(args, "invoice_id", text)) return false;
    return invtool_arg_invoice(bound, args, invoice, text) != INVTOOL_ARG_BAD;
}

static bool put_unlink_refusal(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, invtool_result_t result) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    uint8_t reason = result.outcome == INVTOOL_REFUSED ? result.reason : 0;
    if (reason == INVOICES_REJECT_NOT_LINKED) {
        invtool_put(text, "Refused: invoice ");
        invtool_put_u64(text, invoice);
        return invtool_fail(text, " has no payment link; nothing changed.");
    }
    if (reason != INVOICES_REJECT_REQUEST_ACTIVE) return invtool_put_refusal(text, result, "the link");
    invtool_put(text, "Refused: invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, " is in payment request ");
    invtool_put_u64(text, record->paid_ref);
    invtool_put(text, ", which is ");
    invtool_put_request_word(text, invtool_request_status(ctx, record->paid_ref));
    return invtool_fail(text, "; cancel the request in the bank tools first. Nothing changed.");
}

static bool unlink_payment(core_buf_t *text, invtool_ctx_t *ctx, uint32_t invoice) {
    size_t mark = core_buf_len(text);
    invoices_payment_t payment;
    invtool_result_t result;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.person = ctx->env.call->person;
    payment.paid_by = INVOICES_PAID_BY_NONE;
    payment.decided_utc = ctx->env.call->now_utc;
    invtool_put(text, "Unlinked invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, "; it was ");
    invtool_put_pay(text, ctx, invoice);
    invtool_put_line(text, ".");
    result = invtool_submit(ctx, INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
    if (result.outcome != INVTOOL_ANSWERED) {
        core_buf_truncate(text, mark);
        return put_unlink_refusal(text, ctx, invoice, result);
    }
    invtool_put_invoice_line(text, ctx, invoice);
    invtool_put_warning(text, ctx);
    return true;
}

bool invtool_unlink_invoice_payment(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    uint32_t invoice = 0;
    if (text == NULL || is_error == NULL) return false;
    if (!unlink_args(bound, args, &invoice, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    return invtool_finish(text, is_error, unlink_payment(text, bound, invoice));
}
