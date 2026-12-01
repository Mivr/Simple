#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthcheck/src/monthcheck_internal.h"

static int64_t bank_net(const bankbook_slice_t *slice, int32_t month) {
    const bankbook_line_t *held;
    int64_t sum = 0;
    uint32_t line;
    for (line = 1; (held = bankbook_line(slice, line)) != NULL; line++) {
        int64_t euro = 0;
        if (held->void_reason != 0 || eutime_month_first(held->booked_day) != month) continue;
        if (bankbook_line_euro(slice, line, &euro)) sum += euro;
    }
    return sum;
}

static int64_t cash_net(const ledger_slice_t *ledger, int32_t month) {
    const ledger_record_t *held;
    int64_t sum = 0;
    uint32_t entry;
    for (entry = 1; (held = ledger_entry(ledger, entry)) != NULL; entry++) {
        if ((held->flags & LEDGER_FLAG_VOIDED) != 0 || eutime_month_first(held->night) != month) continue;
        sum += held->direction == LEDGER_OUT ? -(int64_t)held->amount_cents : (int64_t)held->amount_cents;
    }
    return sum;
}

static int64_t invoices_euro(const invoices_slice_t *slice, int32_t month) {
    const invoices_record_t *record;
    int64_t sum = 0;
    uint32_t invoice;
    for (invoice = 1; (record = invoices_record(slice, invoice)) != NULL; invoice++) {
        if (invoices_state(slice, invoice) != INVOICES_READ || record->kind == INVOICES_KIND_PROFORMA) continue;
        if (monthcheck_invoice_month(slice, invoice) == month) sum += invoices_gross_cents(slice, invoice);
    }
    return sum;
}

static int64_t receipts(const sales_slice_t *sales, int32_t month) {
    sales_month_t figures;
    int64_t sum = 0;
    uint8_t register_kind;
    for (register_kind = SALES_REG_DOOR; register_kind <= SALES_REG_BAR; register_kind++) {
        if (!sales_month_register(sales, register_kind, month, &figures)) continue;
        sum += figures.cash_cents + figures.card_cents + figures.other_cents;
    }
    return sum;
}

static const fiscal_report_t *payments_report(const fiscal_slice_t *fiscal, uint8_t device, int32_t month) {
    const fiscal_device_t *record = fiscal_device(fiscal, device);
    const fiscal_report_t *zsum = NULL;
    if (record->mirror == FISCAL_MIRROR_NONE) {
        zsum = fiscal_report(fiscal, device, FISCAL_REPORT_PAYMENTS, month, INVOICES_CURRENCY_EUR, FISCAL_SOURCE_ZSUM);
    }
    if (zsum != NULL) return zsum;
    return fiscal_report(fiscal, device, FISCAL_REPORT_PAYMENTS, month, INVOICES_CURRENCY_EUR, FISCAL_SOURCE_PRINTED);
}

static int64_t fiscal_total(const fiscal_slice_t *fiscal, int32_t month) {
    int64_t sum = 0;
    uint8_t device;
    for (device = 1; fiscal_device(fiscal, device) != NULL; device++) {
        const fiscal_report_t *report = payments_report(fiscal, device, month);
        if (report != NULL) sum += report->amounts[FISCAL_PAY_TOTAL];
    }
    return sum;
}

static bool inputs_complete(const monthcheck_inputs_t *inputs) {
    return inputs->bankbook != NULL && inputs->ledger != NULL && inputs->invoices != NULL && inputs->sales != NULL &&
           inputs->fiscal != NULL && inputs->recon != NULL && inputs->shifts != NULL && inputs->calendar != NULL;
}

bool monthcheck_figures(const monthcheck_inputs_t *inputs, int32_t month_day, monthend_figures_t *out) {
    monthcheck_scope_t scope;
    monthcheck_staffing_t staffing;
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (!monthcheck_scope_of(inputs, month_day, &scope) || !inputs_complete(inputs)) return false;
    if (!recon_reason_sum(inputs->recon, month_day, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_ALL,
                          &out->undocumented_cents)) {
        return false;
    }
    if (!monthcheck_staffing(&scope, &staffing)) return false;
    out->bank_net_cents = bank_net(inputs->bankbook, month_day);
    out->cash_net_cents = cash_net(inputs->ledger, month_day);
    out->invoices_euro_cents = invoices_euro(inputs->invoices, month_day);
    out->receipts_cents = receipts(inputs->sales, month_day);
    out->fiscal_cents = fiscal_total(inputs->fiscal, month_day);
    out->shift_pay_cents = staffing.pay_cents;
    return true;
}

bool monthcheck_changed(const monthcheck_scope_t *scope) {
    const monthend_month_t *row;
    monthend_figures_t now;
    if (!monthcheck_month_closed(scope)) return false;
    row = monthend_month(scope->inputs->monthend, scope->month);
    if (!monthcheck_figures(scope->inputs, scope->month, &now)) return false;
    return now.cash_net_cents != row->figures.cash_net_cents ||
           now.invoices_euro_cents != row->figures.invoices_euro_cents ||
           now.receipts_cents != row->figures.receipts_cents || now.shift_pay_cents != row->figures.shift_pay_cents;
}
