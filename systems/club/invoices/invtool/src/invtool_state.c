#include "systems/club/invoices/invtool/src/invtool_internal.h"

static const invtool_noun_t overdue_noun = {"day overdue", "days overdue"};

static void put_note(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field) {
    invtool_put_or(text, invoices_text(ctx->texts, invoice, field), invoices_text_waiting(ctx->texts, invoice, field),
                   "");
}

static void put_marked(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    invtool_put(text, "not an invoice, marked by ");
    invtool_put_person(text, ctx, record->decided_by);
    core_buf_put_char(text, ' ');
    invtool_put_time(text, record->decided_utc);
    invtool_put(text, ": ");
    put_note(text, ctx, invoice, INVOICES_FIELD_PERSON_NOTE);
}

void invtool_put_state(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    switch (invoices_state(ctx->invoices, invoice)) {
    case INVOICES_NEW: invtool_put(text, "waiting to be read"); return;
    case INVOICES_READ: invtool_put(text, "read"); return;
    case INVOICES_UNREADABLE: invtool_put(text, "unreadable: "); break;
    case INVOICES_SKIPPED: invtool_put(text, "skipped: "); break;
    case INVOICES_NOT_INVOICE:
        if (record->verdict == INVOICES_VERDICT_NOT_INVOICE) {
            put_marked(text, ctx, invoice);
            return;
        }
        invtool_put(text, "not an invoice: ");
        break;
    default: invtool_put(text, "unknown"); return;
    }
    put_note(text, ctx, invoice, INVOICES_FIELD_READER_NOTE);
}

static void put_numbered(core_buf_t *text, const char *before, uint32_t number, const char *after) {
    invtool_put(text, before);
    invtool_put_u64(text, number);
    invtool_put(text, after);
}

static bool put_live_link(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    uint8_t status;
    switch (record->paid_by) {
    case INVOICES_PAID_BY_REQUEST:
        status = invtool_request_status(ctx, record->paid_ref);
        if (status == INVOICES_REQUEST_PAID) put_numbered(text, "paid by bank (request ", record->paid_ref, ")");
        if (status == INVOICES_REQUEST_REQUESTED) {
            put_numbered(text, "payment requested (request ", record->paid_ref, ")");
        }
        return status == INVOICES_REQUEST_PAID || status == INVOICES_REQUEST_REQUESTED;
    case INVOICES_PAID_BY_LEDGER:
        if (invtool_entry_voided(ctx, record->paid_ref)) return false;
        put_numbered(text, "paid in cash (cash entry ", record->paid_ref, ")");
        return true;
    case INVOICES_PAID_ELSEWHERE:
        invtool_put(text, "paid elsewhere: ");
        put_note(text, ctx, invoice, INVOICES_FIELD_PERSON_NOTE);
        return true;
    default: return false;
    }
}

void invtool_put_pay(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    if (invoices_pay_state(ctx->invoices, ctx->ledger, &ctx->requests, invoice) == INVOICES_PAY_NOT_PAYABLE) {
        invtool_put(text, "credit note, nothing to pay");
        return;
    }
    if (put_live_link(text, ctx, invoice)) return;
    if ((record->flags & INVOICES_FLAG_PRINTED_PAID) != 0) {
        invtool_put(text, "paid on the document");
        return;
    }
    invtool_put(text, "unpaid");
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) {
        put_numbered(text, "; request ", record->paid_ref, " was cancelled");
    }
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) {
        put_numbered(text, "; cash entry ", record->paid_ref, " was voided");
    }
}

void invtool_put_due(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    int32_t due = invoices_due_day(ctx->invoices, invoice), today = invtool_today(ctx);
    if (due == 0) {
        invtool_put(text, "due unknown");
        return;
    }
    invtool_put(text, "due ");
    invtool_put_date(text, due);
    if (record->due_day == 0) invtool_put(text, " (none printed)");
    if (today <= due) return;
    if (invoices_pay_state(ctx->invoices, ctx->ledger, &ctx->requests, invoice) != INVOICES_PAY_UNPAID) return;
    invtool_put(text, " (");
    invtool_put_count(text, (uint64_t)((int64_t)today - due), overdue_noun);
    core_buf_put_char(text, ')');
}

void invtool_put_request_word(core_buf_t *text, uint8_t status) {
    switch (status) {
    case INVOICES_REQUEST_REQUESTED: invtool_put(text, "requested"); break;
    case INVOICES_REQUEST_PAID: invtool_put(text, "paid"); break;
    case INVOICES_REQUEST_CANCELLED: invtool_put(text, "cancelled"); break;
    default: invtool_put(text, "unknown"); break;
    }
}
