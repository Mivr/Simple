#include "systems/club/invoices/invtool/src/invtool_internal.h"

static void put_entry_money(core_buf_t *text, const ledger_record_t *record) {
    invtool_put(text, record->direction == LEDGER_OUT ? "out " : "in ");
    invtool_put_euro(text, record->amount_cents);
    invtool_put(text, " on ");
    invtool_put_date(text, record->night);
}

void invtool_put_cash_entry(core_buf_t *text, invtool_ctx_t *ctx, uint32_t entry, bool show_voided) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    size_t linked;
    invtool_put(text, "Cash entry ");
    invtool_put_u64(text, entry);
    if (record == NULL) {
        invtool_put_line(text, ": not in the cash ledger.");
        return;
    }
    invtool_put(text, ": ");
    put_entry_money(text, record);
    invtool_put(text, " | ");
    invtool_put_str(text, ledger_counterparty(ctx->ledger_texts, entry));
    if (show_voided && (record->flags & LEDGER_FLAG_VOIDED) != 0) invtool_put(text, " | VOIDED");
    linked = invoices_of_ledger_entry(ctx->invoices, entry, ctx->ids, INVOICES_CAP);
    invtool_put(text, "; it pays invoices ");
    invtool_put_ids(text, ctx->ids, linked < INVOICES_CAP ? linked : INVOICES_CAP);
    invtool_put_line(text, ".");
}

void invtool_put_cash_candidates(core_buf_t *text, invtool_ctx_t *ctx, uint32_t invoice) {
    size_t found = invoices_cash_candidates(ctx->invoices, ctx->ledger, invoice, ctx->candidates, INVTOOL_CANDIDATES);
    size_t position;
    if (found == 0) {
        invtool_put(text, "No cash entry of ");
        invtool_put_euro(text, invoices_gross_cents(ctx->invoices, invoice));
        invtool_put_line(text, " found near the invoice date.");
        return;
    }
    invtool_put(text, "Possible cash entries: ");
    for (position = 0; position < found && position < INVTOOL_CANDIDATES; position++) {
        const ledger_record_t *record = ledger_entry(ctx->ledger, ctx->candidates[position]);
        if (position > 0) invtool_put(text, ", ");
        invtool_put(text, "entry ");
        invtool_put_u64(text, ctx->candidates[position]);
        if (record == NULL) continue;
        invtool_put(text, " (");
        put_entry_money(text, record);
        invtool_put(text, ", ");
        invtool_put_str(text, ledger_counterparty(ctx->ledger_texts, ctx->candidates[position]));
        core_buf_put_char(text, ')');
    }
    invtool_end_line(text);
}

int64_t invtool_linked_euro(const invtool_ctx_t *ctx, size_t linked) {
    int64_t sum = 0;
    size_t position;
    for (position = 0; position < linked && position < INVOICES_CAP; position++) {
        sum += invoices_gross_cents(ctx->invoices, ctx->ids[position]);
    }
    return sum;
}
