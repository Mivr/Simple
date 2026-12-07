#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/tests/view_pnl_model.h"

static void euro_text(model_text *out, int64_t cents) {
    model_put_cents(out, cents);
    view_pnl_model_put(out, " EUR");
}

static void vat_note(model_text *out, int64_t vat) {
    if (vat == 0) return;
    view_pnl_model_put(out, vat > 0 ? "VAT paid to the tax office: " : "VAT refunded by the tax office: ");
    euro_text(out, vat < 0 ? model_negate(vat) : vat);
    view_pnl_model_put(out, " (not in the result).\n");
}

static bool is_fee_invoice(const model_state *state, uint32_t invoice, int32_t month) {
    const money_invoices_record *record = money_invoices_record_of(state->invoices, invoice);
    int64_t euro = 0;
    return model_counted(state, invoice, month) && view_pnl_model_euro(record, true, &euro) &&
           model_class_of(state, record) == BOOKS_CLASS_FEES;
}

static void fee_note(const model_state *state, model_text *out, int32_t month, uint32_t count) {
    const char *separator = " (";
    if (count == 0u) return;
    view_pnl_model_put(out, "Fee invoices: ");
    view_pnl_model_put_number(out, count);
    for (uint32_t invoice = 1; money_invoices_record_of(state->invoices, invoice) != NULL; invoice++) {
        if (!is_fee_invoice(state, invoice, month)) continue;
        view_pnl_model_put(out, separator);
        view_pnl_model_put(out, "invoice ");
        view_pnl_model_put_number(out, invoice);
        view_pnl_model_put(out, ", ");
        euro_text(out, money_invoices_gross_cents(state->invoices, invoice));
        separator = "; ";
    }
    view_pnl_model_put(out, "), documents of the fee line.\n");
}

static void shift_note(const model_state *state, model_text *out, int32_t month, const model_figures *figures) {
    monthcheck_inputs inputs = {.bank = state->book, .months = state->months, .recon = state->matches, .fiscal = state->fiscal,
                                .ledger = state->ledger, .invoices = state->invoices, .sales = state->sales,
                                .venue = state->venue};
    books_month_figures held;
    int64_t paid = model_negate(figures->undocumented[0]);
    if (!monthcheck_figures(&inputs, month, &held) || (held.shift_pay_cents == 0 && paid == 0)) return;
    view_pnl_model_put(out, "Shift pay owed by the shifts of ");
    model_put_month(out, month);
    view_pnl_model_put(out, ": ");
    euro_text(out, held.shift_pay_cents);
    view_pnl_model_put(out, "; paid as shift pay: ");
    euro_text(out, paid);
    view_pnl_model_put(out, " documented by nothing, ");
    euro_text(out, model_sub(held.shift_pay_cents, paid));
    view_pnl_model_put(out, " not yet paid or paid otherwise.\n");
}

static void card_note(const model_state *state, model_text *out, int32_t month) {
    int64_t bank = 0;
    int64_t receipts = 0;
    for (int32_t night = month; night < eutime_month_next(month); night++) {
        const money_bank_night *acquired = money_bank_night_of(state->bank, night);
        const money_sales_shared_night *sold = money_sales_shared_night_of(state->sales, night);
        if (acquired != NULL) bank = model_add(bank, model_add(acquired->amount_cents, acquired->other_cents));
        if (sold != NULL) receipts = model_add(receipts, sold->card_cents);
    }
    if (bank == 0 && receipts == 0) return;
    view_pnl_model_put(out, "Card income received by the bank: ");
    euro_text(out, bank);
    view_pnl_model_put(out, "; card payments on the receipts: ");
    euro_text(out, receipts);
    view_pnl_model_put(out, ".\n");
}

static void not_counted_note(const model_state *state, model_text *out, int32_t month, uint32_t count) {
    const char *separator = " (invoice ";
    int64_t euro = 0;
    if (count == 0u) return;
    view_pnl_model_put(out, "Not counted: ");
    view_pnl_model_put_number(out, count);
    view_pnl_model_put(out, count == 1u ? " invoice" : " invoices");
    view_pnl_model_put(out, " without a euro amount");
    for (uint32_t invoice = 1; money_invoices_record_of(state->invoices, invoice) != NULL; invoice++) {
        if (!model_counted(state, invoice, month)) continue;
        if (view_pnl_model_euro(money_invoices_record_of(state->invoices, invoice), false, &euro)) continue;
        view_pnl_model_put(out, separator);
        view_pnl_model_put_number(out, invoice);
        separator = ", ";
    }
    view_pnl_model_put(out, ").\n");
}

void model_notes(const model_state *state, model_text *out, const books_answered *answered, const model_figures *figures) {
    int32_t month = answered->month_day;
    vat_note(out, figures->vat);
    fee_note(state, out, month, figures->fee_invoices);
    if (answered->view != BOOKS_VIEW_ACCOUNTING) shift_note(state, out, month, figures);
    if (answered->view != BOOKS_VIEW_ACCOUNTING) card_note(state, out, month);
    not_counted_note(state, out, month, figures->not_counted);
}

static bool changed(const model_state *state, int32_t month) {
    monthcheck_inputs inputs = {.bank = state->book, .months = state->months, .recon = state->matches, .fiscal = state->fiscal,
                                .ledger = state->ledger, .invoices = state->invoices, .sales = state->sales,
                                .venue = state->venue};
    static monthcheck_list list;
    return monthcheck_check(&inputs, month, 0, &list) && list.changed != 0u;
}

static void first_line(const model_state *state, model_text *out, int32_t month) {
    const monthend_month_row *row = monthend_month_of(state->months, month);
    char shown[16];
    int64_t day;
    size_t length;
    view_pnl_model_put(out, "Profit and loss ");
    model_put_month(out, month);
    if (!monthend_month_closed(state->months, month) || row == NULL) {
        view_pnl_model_put(out, " (open; figures can still change).\n");
        return;
    }
    day = eutime_local_day(row->closed_utc, 7200);
    day = day < 0 ? 0 : (day > VIEW_PNL_LAST_DAY ? VIEW_PNL_LAST_DAY : day);
    length = eutime_day_to_text((int32_t)day, shown, sizeof shown);
    shown[length] = 0;
    view_pnl_model_put(out, " (closed on ");
    view_pnl_model_put(out, shown);
    view_pnl_model_put(out, changed(state, month) ? "; figures changed since).\n" : ").\n");
}

model_reply view_pnl_model_month(const model_state *state, const books_answered *answered) {
    static model_text out;
    static model_figures figures;
    out = (model_text){model_buffer(), 0};
    first_line(state, &out, answered->month_day);
    if (answered->view == BOOKS_VIEW_BOTH) view_pnl_model_put(&out, "                                   accounting      real\n");
    model_figures_of(state, answered->month_day, &figures);
    model_rows(&out, answered->view, &figures);
    model_notes(state, &out, answered, &figures);
    out.text[out.used] = 0;
    return (model_reply){.is_error = false, .text = {out.text, out.used}};
}
