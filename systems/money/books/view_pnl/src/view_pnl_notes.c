#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

static void view_pnl_put_vat_line(rows *builder, const view_pnl_figures *figures) {
    if (figures->vat_paid == 0) return;
    rows_literal(builder, figures->vat_paid > 0 ? "VAT paid to the tax office: " : "VAT refunded by the tax office: ");
    words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, view_pnl_magnitude(figures->vat_paid));
    rows_literal(builder, " (not in the result).\n");
}

static bool view_pnl_fee_invoice(const view_pnl_inputs *reads, uint32_t invoice, int32_t month) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    int64_t euro = 0;
    if (!monthcheck_invoice_counted(reads->invoices, invoice, month)) return false;
    if (!euro_from_cents(record->gross_cents, record->currency, &euro)) return false;
    return view_pnl_class_of(reads, record) == BOOKS_CLASS_FEES;
}

static void view_pnl_put_fee_invoices(rows *builder, const view_pnl_inputs *reads, int32_t month, uint32_t count) {
    const char *separator = " (";
    if (count == 0u) return;
    rows_literal(builder, "Fee invoices: ");
    rows_unsigned(builder, VIEW_PNL_KEY_NUMBER, count);
    for (uint32_t invoice = 1; money_invoices_record_of(reads->invoices, invoice) != NULL; invoice++) {
        if (!view_pnl_fee_invoice(reads, invoice, month)) continue;
        rows_literal(builder, separator);
        rows_literal(builder, "invoice ");
        rows_unsigned(builder, VIEW_PNL_KEY_NUMBER, invoice);
        rows_literal(builder, ", ");
        words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, money_invoices_gross_cents(reads->invoices, invoice));
        separator = "; ";
    }
    rows_literal(builder, "), documents of the fee line.\n");
}

static void view_pnl_put_shift_pay(rows *builder, const view_pnl_subject *subject, int32_t month) {
    monthcheck_inputs inputs = view_pnl_check_inputs(&subject->reads);
    books_month_figures held;
    int64_t paid = view_pnl_negate(subject->figures.undocumented[BOOKS_UNDOCUMENTED_SHIFT_PAY - 1]);
    if (!monthcheck_figures(&inputs, month, &held)) return;
    if (held.shift_pay_cents == 0 && paid == 0) return;
    rows_literal(builder, "Shift pay owed by the shifts of ");
    words_put_month(builder, VIEW_PNL_KEY_DATE, month);
    rows_literal(builder, ": ");
    words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, held.shift_pay_cents);
    rows_literal(builder, "; paid as shift pay: ");
    words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, paid);
    rows_literal(builder, " documented by nothing, ");
    words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, view_pnl_sub(held.shift_pay_cents, paid));
    rows_literal(builder, " not yet paid or paid otherwise.\n");
}

static void view_pnl_put_card_income(rows *builder, const view_pnl_inputs *reads, int32_t month) {
    int32_t after = eutime_month_next(month);
    int64_t bank = 0;
    int64_t receipts = 0;
    for (int32_t night = month; night < after; night++) {
        const money_bank_night *acquired = money_bank_night_of(reads->bank, night);
        const money_sales_shared_night *sold = money_sales_shared_night_of(reads->sales, night);
        if (acquired != NULL) bank = view_pnl_sum(bank, view_pnl_sum(acquired->amount_cents, acquired->other_cents));
        if (sold != NULL) receipts = view_pnl_sum(receipts, sold->card_cents);
    }
    if (bank == 0 && receipts == 0) return;
    rows_literal(builder, "Card income received by the bank: ");
    words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, bank);
    rows_literal(builder, "; card payments on the receipts: ");
    words_put_euro(builder, VIEW_PNL_KEY_AMOUNT, receipts);
    rows_literal(builder, ".\n");
}

static void view_pnl_put_not_counted(rows *builder, const view_pnl_inputs *reads, int32_t month, uint32_t count) {
    static const words_noun invoices = {"invoice", "invoices"};
    const char *separator = " (invoice ";
    int64_t euro = 0;
    if (count == 0u) return;
    rows_literal(builder, "Not counted: ");
    words_put_count(builder, VIEW_PNL_KEY_NUMBER, count, &invoices);
    rows_literal(builder, " without a euro amount");
    for (uint32_t invoice = 1; money_invoices_record_of(reads->invoices, invoice) != NULL; invoice++) {
        const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
        if (!monthcheck_invoice_counted(reads->invoices, invoice, month)) continue;
        if (euro_from_cents(record->net_cents, record->currency, &euro)) continue;
        rows_literal(builder, separator);
        rows_unsigned(builder, VIEW_PNL_KEY_NUMBER, invoice);
        separator = ", ";
    }
    rows_literal(builder, ").\n");
}

void view_pnl_put_notes(rows *builder, const view_pnl_subject *subject) {
    const view_pnl_inputs *reads = &subject->reads;
    int32_t month = subject->answered->month_day;
    bool real = subject->answered->view != BOOKS_VIEW_ACCOUNTING;
    view_pnl_put_vat_line(builder, &subject->figures);
    view_pnl_put_fee_invoices(builder, reads, month, subject->figures.fee_invoices);
    if (real) view_pnl_put_shift_pay(builder, subject, month);
    if (real) view_pnl_put_card_income(builder, reads, month);
    view_pnl_put_not_counted(builder, reads, month, subject->figures.not_counted);
}
