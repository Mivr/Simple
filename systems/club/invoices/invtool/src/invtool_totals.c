#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

static const invtool_noun_t group_noun = {"group", "groups"};
static const invtool_noun_t invoice_noun = {"invoice", "invoices"};
static const invtool_noun_t requested_noun = {"payment requested", "payments requested"};
static const invtool_noun_t hidden_noun = {"more group not shown.", "more groups not shown."};
static const invtool_noun_t duplicate_noun = {"possible duplicate not summed", "possible duplicates not summed"};

static invtool_group_t *group_of(invtool_ctx_t *ctx, invtool_totals_t *totals, const invoices_record_t *record,
                                 uint32_t invoice) {
    size_t position;
    for (position = 0; position < totals->groups; position++) {
        const invoices_record_t *first = invoices_record(ctx->invoices, ctx->groups[position].first);
        if (first->iban == record->iban && memcmp(first->eik, record->eik, sizeof record->eik) == 0) {
            return &ctx->groups[position];
        }
    }
    if (totals->groups >= INVTOOL_GROUPS_CAP) return NULL;
    memset(&ctx->groups[totals->groups], 0, sizeof ctx->groups[0]);
    ctx->groups[totals->groups].first = invoice;
    ctx->groups[totals->groups].iban = record->iban;
    return &ctx->groups[totals->groups++];
}

static void count_unpaid(invtool_ctx_t *ctx, invtool_totals_t *totals, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    uint32_t twin = invoices_twin(ctx->invoices, ctx->texts, invoice);
    invtool_group_t *group;
    int64_t euro = 0;
    if (!invoices_to_euro(record->gross_cents, record->currency, &euro)) {
        totals->other++;
        return;
    }
    if (twin != 0 && twin < invoice) {
        totals->duplicates++;
        return;
    }
    totals->euro_cents += euro;
    totals->invoices++;
    group = group_of(ctx, totals, record, invoice);
    if (group == NULL) return;
    group->invoices++;
    group->euro_cents += euro;
    if (invoices_pay_state(ctx->invoices, ctx->ledger, &ctx->requests, invoice) == INVOICES_PAY_REQUESTED) {
        group->requested++;
    }
}

static void count_paid(const invtool_ctx_t *ctx, invtool_totals_t *totals, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    int64_t euro = 0;
    if (!invoices_to_euro(record->gross_cents, record->currency, &euro)) return;
    totals->euro_cents += euro;
    totals->invoices++;
}

invtool_totals_t invtool_totals_count(invtool_ctx_t *ctx, uint8_t status, size_t matched) {
    invtool_totals_t totals;
    size_t position;
    memset(&totals, 0, sizeof totals);
    totals.status = status;
    for (position = 0; position < matched && position < INVOICES_CAP; position++) {
        if (status == INVOICES_LIST_UNPAID) count_unpaid(ctx, &totals, ctx->ids[position]);
        if (status == INVOICES_LIST_PAID) count_paid(ctx, &totals, ctx->ids[position]);
    }
    return totals;
}

static void put_group(core_buf_t *text, const invtool_ctx_t *ctx, const invtool_group_t *group) {
    invtool_put_or(text, invoices_text(ctx->texts, group->first, INVOICES_FIELD_SUPPLIER), false,
                   "(supplier not read)");
    invtool_put(text, " | EIK ");
    invtool_put_or(text, invoices_code(ctx->invoices, group->first, INVOICES_FIELD_EIK), false, "none");
    invtool_put(text, " | IBAN ");
    invtool_put_or(text, invoices_code(ctx->invoices, group->first, INVOICES_FIELD_IBAN), false, "none");
    invtool_put(text, " | ");
    invtool_put_count(text, group->invoices, invoice_noun);
    invtool_put(text, " | ");
    invtool_put_euro(text, group->euro_cents);
    if (group->requested > 0) {
        invtool_put(text, " | ");
        invtool_put_count(text, group->requested, requested_noun);
    }
    invtool_end_line(text);
}

static void put_unpaid(core_buf_t *text, const invtool_ctx_t *ctx, const invtool_totals_t *totals) {
    size_t position;
    invtool_put(text, "To pay, by supplier and IBAN (");
    invtool_put_count(text, totals->groups, group_noun);
    invtool_put_line(text, "):");
    for (position = 0; position < totals->groups && position < INVTOOL_GROUPS_SHOWN; position++) {
        put_group(text, ctx, &ctx->groups[position]);
    }
    if (totals->groups > INVTOOL_GROUPS_SHOWN) {
        invtool_put_count(text, totals->groups - INVTOOL_GROUPS_SHOWN, hidden_noun);
        invtool_end_line(text);
    }
    invtool_put(text, "Total unpaid: ");
    invtool_put_euro(text, totals->euro_cents);
    invtool_put(text, " in ");
    invtool_put_count(text, totals->invoices, invoice_noun);
    if (totals->other > 0) {
        invtool_put(text, "; ");
        invtool_put_u64(text, totals->other);
        invtool_put(text, " in other currencies not summed");
    }
    if (totals->duplicates > 0) {
        invtool_put(text, "; ");
        invtool_put_count(text, totals->duplicates, duplicate_noun);
    }
    invtool_put_line(text, ".");
}

void invtool_put_totals(core_buf_t *text, const invtool_ctx_t *ctx, const invtool_totals_t *totals) {
    if (totals->status == INVOICES_LIST_UNPAID) {
        put_unpaid(text, ctx, totals);
        return;
    }
    if (totals->status != INVOICES_LIST_PAID) return;
    invtool_put(text, "Total paid: ");
    invtool_put_euro(text, totals->euro_cents);
    invtool_put(text, " in ");
    invtool_put_count(text, totals->invoices, invoice_noun);
    invtool_put_line(text, ".");
}
