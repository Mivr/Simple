#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

static size_t view_pnl_eik_length(const money_invoices_record *record) {
    size_t length = 0;
    while (length < sizeof record->eik && record->eik[length] != 0) length++;
    return length;
}

bool view_pnl_eik_is(const money_invoices_record *record, core_str_t eik) {
    return core_str_eq((core_str_t){record->eik, view_pnl_eik_length(record)}, eik);
}

bool view_pnl_counted(const view_pnl_inputs *reads, uint32_t invoice, int32_t month) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    if (record == NULL || money_invoices_state_of(reads->invoices, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && monthcheck_invoice_month_issued(reads->invoices, invoice) == month;
}

uint8_t view_pnl_class_of(const view_pnl_inputs *reads, const money_invoices_record *record) {
    size_t length = view_pnl_eik_length(record);
    uint8_t class_kind;
    if (length == 0u) return BOOKS_CLASS_NONE;
    class_kind = monthend_class_of(reads->months, (core_str_t){record->eik, length});
    return class_kind > BOOKS_CLASS_MAX ? (uint8_t)BOOKS_CLASS_NONE : class_kind;
}

bool view_pnl_purchase_euro(const money_invoices_record *record, int64_t *euro) {
    if (!euro_from_cents(record->net_cents, record->currency, euro)) return false;
    if (record->kind == INVOICES_KIND_CREDIT_NOTE && *euro > 0) *euro = -*euro;
    return true;
}

static bool view_pnl_eik_seen(const view_pnl_inputs *reads, const money_invoices_record *record, uint32_t seen) {
    for (uint32_t place = 0; place < seen; place++) {
        const money_invoices_record *other = money_invoices_record_of(reads->invoices, reads->scratch->seen[place]);
        if (other != NULL && memcmp(other->eik, record->eik, sizeof record->eik) == 0) return true;
    }
    return false;
}

static void view_pnl_count_unclassified(const view_pnl_inputs *reads, uint32_t invoice, view_pnl_figures *figures) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    uint32_t seen = figures->unclassified_eiks < VIEW_PNL_SEEN_CAP ? figures->unclassified_eiks : VIEW_PNL_SEEN_CAP;
    if (view_pnl_eik_seen(reads, record, seen)) return;
    if (seen < VIEW_PNL_SEEN_CAP) reads->scratch->seen[seen] = invoice;
    figures->unclassified_eiks++;
}

static void view_pnl_add_purchase(const view_pnl_inputs *reads, uint32_t invoice, view_pnl_figures *figures) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    int64_t euro = 0;
    uint8_t class_kind;
    if (!view_pnl_purchase_euro(record, &euro)) {
        figures->not_counted++;
        return;
    }
    class_kind = view_pnl_class_of(reads, record);
    if (class_kind == BOOKS_CLASS_FEES) {
        figures->fee_invoices++;
        return;
    }
    if (class_kind == BOOKS_CLASS_NONE) view_pnl_count_unclassified(reads, invoice, figures);
    figures->purchases[class_kind] = view_pnl_sub(figures->purchases[class_kind], euro);
}

static void view_pnl_add_purchases(const view_pnl_inputs *reads, int32_t month, view_pnl_figures *figures) {
    for (uint32_t invoice = 1; money_invoices_record_of(reads->invoices, invoice) != NULL; invoice++) {
        if (view_pnl_counted(reads, invoice, month)) view_pnl_add_purchase(reads, invoice, figures);
    }
}

static bool view_pnl_fee_member(const view_pnl_inputs *reads, const recon_member *member, int32_t month) {
    const recon_match *match = recon_match_of(reads->matches, member->match);
    const money_invoices_record *record;
    if (member->kind != BOOKS_MEMBER_INVOICE || match == NULL || match->month_day != month) return false;
    if ((match->flags & RECON_MATCH_DISSOLVED) != 0 || (match->flags & RECON_MATCH_BALANCED) == 0) return false;
    record = money_invoices_record_of(reads->invoices, member->ref);
    return record != NULL && view_pnl_class_of(reads, record) == BOOKS_CLASS_FEES;
}

static int64_t view_pnl_fee_invoice_money(const view_pnl_inputs *reads, int32_t month) {
    int64_t sum = 0;
    uint32_t used = reads->matches->n_members < RECON_MEMBERS_CAP ? reads->matches->n_members : RECON_MEMBERS_CAP;
    for (uint32_t place = 0; place < used; place++) {
        const recon_member *member = &reads->matches->members[place];
        if (view_pnl_fee_member(reads, member, month)) sum = view_pnl_sum(sum, member->amount_cents);
    }
    return sum;
}

static int64_t view_pnl_reason_money(const view_pnl_inputs *reads, int32_t month, uint8_t reason, uint8_t undocumented) {
    recon_reason_filter filter = {.reason = reason, .undocumented = undocumented};
    int64_t sum = 0;
    if (!recon_reason_sum(reads->matches, month, filter, &sum)) return 0;
    return sum;
}

static void view_pnl_add_money(const view_pnl_inputs *reads, int32_t month, view_pnl_figures *figures) {
    int64_t fees = view_pnl_sum(view_pnl_reason_money(reads, month, BOOKS_REASON_FEE, 0), view_pnl_fee_invoice_money(reads, month));
    figures->fees = view_pnl_negate(fees);
    figures->salaries = view_pnl_negate(view_pnl_reason_money(reads, month, BOOKS_REASON_SALARY, 0));
    figures->contributions = view_pnl_negate(view_pnl_reason_money(reads, month, BOOKS_REASON_CONTRIBUTIONS, 0));
    figures->other_taxes = view_pnl_negate(view_pnl_reason_money(reads, month, BOOKS_REASON_OTHER_TAX, 0));
    figures->vat_paid = view_pnl_reason_money(reads, month, BOOKS_REASON_VAT, 0);
    for (uint8_t kind = 0; kind < VIEW_PNL_UNDOCUMENTED_KINDS; kind++) {
        int64_t held = view_pnl_reason_money(reads, month, BOOKS_REASON_UNDOCUMENTED, (uint8_t)(kind + BOOKS_UNDOCUMENTED_SHIFT_PAY));
        figures->undocumented[kind] = view_pnl_negate(held);
    }
}

void view_pnl_sums(view_pnl_subject *subject, int32_t month) {
    memset(&subject->figures, 0, sizeof subject->figures);
    view_pnl_add_sales(&subject->reads, month, &subject->figures);
    view_pnl_add_purchases(&subject->reads, month, &subject->figures);
    view_pnl_add_money(&subject->reads, month, &subject->figures);
}

int64_t view_pnl_result(const view_pnl_figures *figures) {
    int64_t result = view_pnl_sum(figures->sales, figures->fees);
    result = view_pnl_sum(result, figures->salaries);
    result = view_pnl_sum(result, figures->contributions);
    result = view_pnl_sum(result, figures->other_taxes);
    for (size_t slot = 0; slot < VIEW_PNL_CLASS_SLOTS; slot++) result = view_pnl_sum(result, figures->purchases[slot]);
    return result;
}
