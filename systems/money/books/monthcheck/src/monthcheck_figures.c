#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static int64_t bank_net(const bankbook_book *bank, int32_t month) {
    uint32_t used = monthcheck_lines_used(bank);
    int64_t sum = 0;
    for (uint32_t line = 1; line <= used; line++) {
        const books_bankbook_line_set *held = bankbook_line_of(bank, line);
        int64_t euro = 0;
        if (held == NULL || held->void_reason != 0 || eutime_month_first(held->booked_day) != month) continue;
        if (bankbook_line_euro(bank, line, &euro)) sum = monthcheck_sum(sum, euro);
    }
    return sum;
}

static int64_t cash_net(const money_ledger_shared_ledger *ledger, int32_t month) {
    const money_ledger_shared_record *held;
    int64_t sum = 0;
    for (uint32_t entry = 1; (held = money_ledger_shared_entry(ledger, entry)) != NULL; entry++) {
        if ((held->flags & LEDGER_SHARED_FLAG_VOIDED) != 0 || eutime_month_first(held->night) != month) continue;
        sum += held->direction == LEDGER_SHARED_OUT ? -(int64_t)held->amount_cents : (int64_t)held->amount_cents;
    }
    return sum;
}

static int64_t invoices_euro(const money_invoices_slice *slice, int32_t month) {
    const money_invoices_record *record;
    int64_t sum = 0;
    for (uint32_t invoice = 1; (record = money_invoices_record_of(slice, invoice)) != NULL; invoice++) {
        if (money_invoices_state_of(slice, invoice) != INVOICES_READ || record->kind == INVOICES_KIND_PROFORMA) continue;
        if (monthcheck_invoice_month(slice, invoice) == month) sum += money_invoices_gross_cents(slice, invoice);
    }
    return sum;
}

static int64_t receipts(const money_sales_shared_sales *sales, int32_t month) {
    money_sales_shared_month figures;
    int64_t sum = 0;
    for (uint8_t register_kind = MONEY_REG_DOOR; register_kind <= MONEY_REG_BAR; register_kind++) {
        if (!money_sales_shared_month_register(sales, register_kind, month, &figures)) continue;
        sum = monthcheck_sum(sum, monthcheck_sum(figures.cash_cents, monthcheck_sum(figures.card_cents,
                                                                                    figures.other_cents)));
    }
    return sum;
}

static const books_fiscal_report_set *payments_report(const fiscal_book *fiscal, uint8_t device, int32_t month) {
    fiscal_key key = {.month_day = month, .currency = FISCAL_EURO, .device = device, .kind = BOOKS_REPORT_PAYMENTS,
                      .source = BOOKS_REPORT_ZSUM};
    const books_fiscal_report_set *zsum = NULL;
    if (fiscal_device(fiscal, device)->mirror == BOOKS_MIRROR_NONE) zsum = fiscal_report(fiscal, &key);
    if (zsum != NULL) return zsum;
    key.source = BOOKS_REPORT_PRINTED;
    return fiscal_report(fiscal, &key);
}

static int64_t fiscal_total(const fiscal_book *fiscal, int32_t month) {
    int64_t sum = 0;
    for (uint8_t device = 1; fiscal_device(fiscal, device) != NULL; device++) {
        const books_fiscal_report_set *report = payments_report(fiscal, device, month);
        if (report != NULL) sum = monthcheck_sum(sum, report->amounts[FISCAL_PAY_TOTAL]);
    }
    return sum;
}

static bool inputs_complete(const monthcheck_inputs *inputs) {
    return inputs->bank != NULL && inputs->ledger != NULL && inputs->invoices != NULL && inputs->sales != NULL &&
           inputs->fiscal != NULL && inputs->recon != NULL && inputs->venue != NULL;
}

bool monthcheck_figures(const monthcheck_inputs *inputs, int32_t month_day, books_month_figures *result) {
    monthcheck_scope scope;
    monthcheck_staffing staffing;
    recon_reason_filter filter = {.reason = BOOKS_REASON_UNDOCUMENTED, .undocumented = BOOKS_UNDOCUMENTED_ALL};
    if (result == NULL) return false;
    memset(result, 0, sizeof *result);
    if (!monthcheck_scope_of(inputs, month_day, &scope) || !inputs_complete(inputs)) return false;
    if (!recon_reason_sum(inputs->recon, month_day, filter, &result->undocumented_cents)) return false;
    if (!monthcheck_staffing_of(&scope, &staffing)) return false;
    result->bank_net_cents = bank_net(inputs->bank, month_day);
    result->cash_net_cents = cash_net(inputs->ledger, month_day);
    result->invoices_euro_cents = invoices_euro(inputs->invoices, month_day);
    result->receipts_cents = receipts(inputs->sales, month_day);
    result->fiscal_cents = fiscal_total(inputs->fiscal, month_day);
    result->shift_pay_cents = staffing.pay_cents;
    return true;
}

bool monthcheck_changed(const monthcheck_scope *scope) {
    const monthend_month_row *month;
    books_month_figures now;
    if (!monthcheck_month_closed(scope)) return false;
    month = monthend_month_of(scope->inputs->months, scope->month);
    if (!monthcheck_figures(scope->inputs, scope->month, &now)) return false;
    return now.cash_net_cents != month->figures.cash_net_cents ||
           now.invoices_euro_cents != month->figures.invoices_euro_cents ||
           now.receipts_cents != month->figures.receipts_cents ||
           now.shift_pay_cents != month->figures.shift_pay_cents;
}

bool monthcheck_month_changed(const monthcheck_inputs *inputs, int32_t month_day) {
    monthcheck_scope scope;
    return monthcheck_scope_of(inputs, month_day, &scope) && monthcheck_changed(&scope);
}
