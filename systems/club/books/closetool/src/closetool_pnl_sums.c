#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_pnl.h"

int32_t closetool_invoice_month(const invoices_record_t *record) {
    return eutime_month_first(record->tax_day != 0 ? record->tax_day : record->issued_day);
}

uint8_t closetool_invoice_class(const closetool_run_t *run, const invoices_record_t *record) {
    core_str_t eik;
    eik.ptr = record->eik;
    eik.len = closetool_bounded(record->eik, sizeof record->eik);
    return eik.len == 0 ? MONTHEND_CLASS_NONE : monthend_class(run->months, eik);
}

bool closetool_counted_invoice(const closetool_run_t *run, uint32_t invoice, int32_t month) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    if (record == NULL || invoices_state(run->invoices, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && closetool_invoice_month(record) == month;
}

static bool purchase_euro(const invoices_record_t *record, int64_t *euro) {
    int64_t amount = CLOSETOOL_VAT_REGISTERED ? record->net_cents : record->gross_cents;
    if (!invoices_to_euro(amount, record->currency, euro)) return false;
    if (record->kind == INVOICES_KIND_CREDIT_NOTE && *euro > 0) *euro = -*euro;
    return true;
}

static bool eik_seen(const closetool_run_t *run, const invoices_record_t *record, uint32_t seen) {
    uint32_t position;
    for (position = 0; position < seen; position++) {
        const invoices_record_t *other = invoices_record(run->invoices, run->ctx->rows[position]);
        if (other != NULL && memcmp(other->eik, record->eik, sizeof record->eik) == 0) return true;
    }
    return false;
}

static void count_unclassified(closetool_run_t *run, uint32_t invoice, closetool_pnl_t *out) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    uint32_t seen = out->unclassified_eiks < CLOSETOOL_PAGE_ROWS ? out->unclassified_eiks : CLOSETOOL_PAGE_ROWS;
    if (eik_seen(run, record, seen)) return;
    if (seen < CLOSETOOL_PAGE_ROWS) run->ctx->rows[seen] = invoice;
    out->unclassified_eiks++;
}

static void add_purchases(closetool_run_t *run, int32_t month, closetool_pnl_t *out) {
    const invoices_record_t *record;
    uint32_t invoice;
    for (invoice = 1; (record = invoices_record(run->invoices, invoice)) != NULL; invoice++) {
        uint8_t class_kind;
        int64_t euro = 0;
        if (!closetool_counted_invoice(run, invoice, month)) continue;
        if (!purchase_euro(record, &euro)) {
            out->not_counted++;
            continue;
        }
        class_kind = closetool_invoice_class(run, record);
        if (class_kind == MONTHEND_CLASS_FEES) {
            out->fee_invoices++;
            continue;
        }
        if (class_kind == MONTHEND_CLASS_NONE) count_unclassified(run, invoice, out);
        out->purchases[class_kind] -= euro;
    }
}

static bool fee_invoice_member(const closetool_run_t *run, const recon_member_rec_t *member, int32_t month) {
    const recon_match_t *match = recon_match(run->recon, member->match);
    const invoices_record_t *record;
    if (member->kind != RECON_INVOICE || match == NULL || match->month_day != month) return false;
    if ((match->flags & RECON_MATCH_DISSOLVED) != 0 || (match->flags & RECON_MATCH_BALANCED) == 0) return false;
    record = invoices_record(run->invoices, member->ref);
    return record != NULL && closetool_invoice_class(run, record) == MONTHEND_CLASS_FEES;
}

static int64_t fee_invoice_money(const closetool_run_t *run, int32_t month) {
    int64_t sum = 0;
    uint32_t position;
    for (position = 0; position < run->recon->n_members && position < RECON_MEMBERS_CAP; position++) {
        const recon_member_rec_t *member = &run->recon->members[position];
        if (fee_invoice_member(run, member, month)) sum += member->amount_cents;
    }
    return sum;
}

static int64_t reason_money(const closetool_run_t *run, int32_t month, uint8_t reason, uint8_t undocumented) {
    int64_t sum = 0;
    if (!recon_reason_sum(run->recon, month, reason, undocumented, &sum)) return 0;
    return sum;
}

static void add_money(const closetool_run_t *run, int32_t month, closetool_pnl_t *out) {
    uint8_t kind;
    if (run->recon == NULL) return;
    out->fees = -(reason_money(run, month, RECON_REASON_FEE, 0) + fee_invoice_money(run, month));
    out->salaries = -reason_money(run, month, RECON_REASON_SALARY, 0);
    out->contributions = -reason_money(run, month, RECON_REASON_CONTRIBUTIONS, 0);
    out->other_taxes = -reason_money(run, month, RECON_REASON_OTHER_TAX, 0);
    out->vat_paid = reason_money(run, month, RECON_REASON_VAT, 0);
    for (kind = 0; kind < CLOSETOOL_PNL_UNDOCUMENTED; kind++) {
        out->undocumented[kind] =
            -reason_money(run, month, RECON_REASON_UNDOCUMENTED, (uint8_t)(kind + RECON_UNDOCUMENTED_SHIFT_PAY));
    }
}

static uint8_t sources_of(const closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_device_t *record;
    uint8_t device, from = 0;
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        bool printed = fiscal_report(run->fiscal, device, FISCAL_REPORT_VAT, month, CLOSETOOL_EUR,
                                     FISCAL_SOURCE_PRINTED) != NULL ||
                       fiscal_report(run->fiscal, device, FISCAL_REPORT_PAYMENTS, month, CLOSETOOL_EUR,
                                     FISCAL_SOURCE_PRINTED) != NULL;
        bool summed = fiscal_report(run->fiscal, device, FISCAL_REPORT_VAT, month, CLOSETOOL_EUR,
                                    FISCAL_SOURCE_ZSUM) != NULL;
        if (record->register_kind != register_kind || !fiscal_active(run->fiscal, device, month)) continue;
        if (record->mirror == FISCAL_MIRROR_POS && printed) from |= CLOSETOOL_FROM_REPORTS;
        if (record->mirror != FISCAL_MIRROR_POS && summed) from |= CLOSETOOL_FROM_ZSUMS;
        if (record->mirror != FISCAL_MIRROR_POS && !summed && printed) from |= CLOSETOOL_FROM_PRINTED;
    }
    return from;
}

static void add_sales(closetool_run_t *run, int32_t month, closetool_pnl_t *out) {
    uint8_t register_kind;
    if (run->fiscal == NULL || run->sales == NULL) return;
    for (register_kind = SALES_REG_DOOR; register_kind <= SALES_REG_OTHER; register_kind++) {
        fiscal_register_month_t *figures = &run->ctx->registers[register_kind - 1u];
        int64_t net;
        if (!fiscal_register_month(run->fiscal, run->sales, register_kind, month, figures)) continue;
        net = figures->vat[FISCAL_GROUP_B] + figures->vat[FISCAL_GROUP_V] + figures->vat[FISCAL_GROUP_G] -
              figures->vat[FISCAL_VAT_TOTAL];
        out->sales += net;
        out->tips += figures->vat[FISCAL_GROUP_A];
        if (net == 0 && figures->vat[FISCAL_GROUP_A] == 0) continue;
        out->sales_from[register_kind - 1u] = sources_of(run, register_kind, month);
        if (figures->from_receipts) out->sales_from[register_kind - 1u] |= CLOSETOOL_FROM_RECEIPTS;
    }
}

bool closetool_pnl_sums(closetool_run_t *run, int32_t month, closetool_pnl_t *out) {
    memset(out, 0, sizeof *out);
    add_sales(run, month, out);
    if (run->invoices != NULL) add_purchases(run, month, out);
    add_money(run, month, out);
    return true;
}

int64_t closetool_pnl_result(const closetool_pnl_t *pnl) {
    int64_t result = pnl->sales + pnl->fees + pnl->salaries + pnl->contributions + pnl->other_taxes;
    size_t slot;
    for (slot = 0; slot < CLOSETOOL_PNL_CLASS_SLOTS; slot++) result += pnl->purchases[slot];
    return result;
}
