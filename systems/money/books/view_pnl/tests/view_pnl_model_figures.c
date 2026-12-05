#include <string.h>

#include "systems/money/books/view_pnl/tests/view_pnl_model.h"

static bool has_report(const fiscal_book *book, uint8_t device, int32_t month, uint8_t kind, uint8_t source) {
    fiscal_key key = {.month_day = month, .currency = FISCAL_EURO, .device = device, .kind = kind, .source = source};
    return fiscal_report(book, &key) != NULL;
}

static uint8_t device_sources(const fiscal_book *book, uint8_t device, int32_t month, uint8_t mirror) {
    bool printed = has_report(book, device, month, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED) ||
                   has_report(book, device, month, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED);
    bool summed = has_report(book, device, month, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM);
    if (mirror == BOOKS_MIRROR_POS) return printed ? 1u : 0u;
    if (summed) return 2u;
    return printed ? 4u : 0u;
}

static uint8_t register_sources(const fiscal_book *book, uint8_t register_kind, int32_t month) {
    uint8_t from = 0;
    for (uint8_t device = 1; fiscal_device(book, device) != NULL; device++) {
        const books_fiscal_device_set *record = fiscal_device(book, device);
        if (record->register_kind == register_kind && fiscal_active(book, device, month)) {
            from |= device_sources(book, device, month, record->mirror);
        }
    }
    return from;
}

static void sales_of(const model_state *state, int32_t month, model_figures *figures) {
    for (uint8_t kind = BOOKS_REGISTER_DOOR; kind <= BOOKS_REGISTER_OTHER; kind++) {
        fiscal_month asked = {.month_day = month, .register_kind = kind};
        fiscal_register_month held;
        int64_t net;
        if (!fiscal_register_month_of(state->fiscal, state->sales, &asked, &held)) continue;
        net = model_add(held.vat[FISCAL_GROUP_B], held.vat[FISCAL_GROUP_V]);
        net = model_sub(model_add(net, held.vat[FISCAL_GROUP_G]), held.vat[FISCAL_VAT_TOTAL]);
        figures->sales = model_add(figures->sales, net);
        figures->tips = model_add(figures->tips, held.vat[FISCAL_GROUP_A]);
        if (net == 0 && held.vat[FISCAL_GROUP_A] == 0) continue;
        figures->from[kind - 1u] = register_sources(state->fiscal, kind, month) | (held.from_receipts != 0u ? 8u : 0u);
    }
}

static bool seen_before(const model_state *state, const uint32_t *seen, uint32_t count, const money_invoices_record *record) {
    for (uint32_t place = 0; place < count; place++) {
        const money_invoices_record *other = money_invoices_record_of(state->invoices, seen[place]);
        if (other != NULL && memcmp(other->eik, record->eik, sizeof record->eik) == 0) return true;
    }
    return false;
}

static void purchase(const model_state *state, uint32_t invoice, model_figures *figures, uint32_t *seen) {
    const money_invoices_record *record = money_invoices_record_of(state->invoices, invoice);
    int64_t euro = 0;
    uint8_t class_kind;
    uint32_t known = figures->eiks < MODEL_SEEN_CAP ? figures->eiks : MODEL_SEEN_CAP;
    if (!model_euro(record, false, &euro)) {
        figures->not_counted++;
        return;
    }
    if (record->kind == INVOICES_KIND_CREDIT_NOTE && euro > 0) euro = -euro;
    class_kind = model_class_of(state, record);
    if (class_kind == BOOKS_CLASS_FEES) {
        figures->fee_invoices++;
        return;
    }
    if (class_kind == BOOKS_CLASS_NONE && !seen_before(state, seen, known, record)) {
        if (known < MODEL_SEEN_CAP) seen[known] = invoice;
        figures->eiks++;
    }
    figures->purchases[class_kind] = model_sub(figures->purchases[class_kind], euro);
}

static int64_t reason_sum(const model_state *state, int32_t month, uint8_t reason, uint8_t undocumented) {
    recon_reason_filter filter = {.reason = reason, .undocumented = undocumented};
    int64_t sum = 0;
    return recon_reason_sum(state->matches, month, filter, &sum) ? sum : 0;
}

static bool fee_member(const model_state *state, const recon_member *member, int32_t month) {
    const recon_match *match = recon_match_of(state->matches, member->match);
    const money_invoices_record *record;
    if (member->kind != BOOKS_MEMBER_INVOICE || match == NULL || match->month_day != month) return false;
    if ((match->flags & RECON_MATCH_DISSOLVED) != 0u || (match->flags & RECON_MATCH_BALANCED) == 0u) return false;
    record = money_invoices_record_of(state->invoices, member->ref);
    return record != NULL && model_class_of(state, record) == BOOKS_CLASS_FEES;
}

static int64_t fee_money(const model_state *state, int32_t month) {
    int64_t sum = reason_sum(state, month, BOOKS_REASON_FEE, 0);
    uint32_t used = state->matches->n_members < RECON_MEMBERS_CAP ? state->matches->n_members : RECON_MEMBERS_CAP;
    for (uint32_t place = 0; place < used; place++) {
        const recon_member *member = &state->matches->members[place];
        if (fee_member(state, member, month)) sum = model_add(sum, member->amount_cents);
    }
    return sum;
}

static void money_of(const model_state *state, int32_t month, model_figures *figures) {
    figures->fees = model_negate(fee_money(state, month));
    figures->salaries = model_negate(reason_sum(state, month, BOOKS_REASON_SALARY, 0));
    figures->contributions = model_negate(reason_sum(state, month, BOOKS_REASON_CONTRIBUTIONS, 0));
    figures->other_taxes = model_negate(reason_sum(state, month, BOOKS_REASON_OTHER_TAX, 0));
    figures->vat = reason_sum(state, month, BOOKS_REASON_VAT, 0);
    for (uint8_t kind = 0; kind < 3u; kind++) {
        int64_t held = reason_sum(state, month, BOOKS_REASON_UNDOCUMENTED, (uint8_t)(BOOKS_UNDOCUMENTED_SHIFT_PAY + kind));
        figures->undocumented[kind] = model_negate(held);
    }
}

void model_figures_of(const model_state *state, int32_t month, model_figures *figures) {
    static uint32_t seen[MODEL_SEEN_CAP];
    memset(figures, 0, sizeof *figures);
    sales_of(state, month, figures);
    for (uint32_t invoice = 1; money_invoices_record_of(state->invoices, invoice) != NULL; invoice++) {
        if (model_counted(state, invoice, month)) purchase(state, invoice, figures, seen);
    }
    money_of(state, month, figures);
}
