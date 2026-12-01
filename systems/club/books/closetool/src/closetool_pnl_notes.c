#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_pnl.h"

static void put_vat_line(core_buf_t *text, const closetool_pnl_t *pnl) {
    if (pnl->vat_paid == 0) return;
    closetool_put(text, pnl->vat_paid > 0 ? "VAT paid to the tax office: " : "VAT refunded by the tax office: ");
    closetool_put_eur(text, closetool_magnitude(pnl->vat_paid));
    closetool_put_line(text, " (not in the result).");
}

static bool fee_invoice(const closetool_run_t *run, uint32_t invoice, int32_t month) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    int64_t euro = 0;
    if (!closetool_counted_invoice(run, invoice, month)) return false;
    if (!invoices_to_euro(record->gross_cents, record->currency, &euro)) return false;
    return closetool_invoice_class(run, record) == MONTHEND_CLASS_FEES;
}

static void put_fee_invoices(core_buf_t *text, const closetool_run_t *run, int32_t month, const closetool_pnl_t *pnl) {
    const char *separator = " (";
    uint32_t invoice;
    if (pnl->fee_invoices == 0) return;
    closetool_put(text, "Fee invoices: ");
    core_buf_put_u64(text, pnl->fee_invoices);
    for (invoice = 1; invoices_record(run->invoices, invoice) != NULL; invoice++) {
        if (!fee_invoice(run, invoice, month)) continue;
        closetool_put(text, separator);
        closetool_put(text, "invoice ");
        core_buf_put_u64(text, invoice);
        closetool_put(text, ", ");
        closetool_put_eur(text, invoices_gross_cents(run->invoices, invoice));
        separator = "; ";
    }
    closetool_put_line(text, "), documents of the fee line.");
}

static void put_shift_pay(core_buf_t *text, closetool_run_t *run, int32_t month, const closetool_pnl_t *pnl) {
    int64_t paid = -pnl->undocumented[RECON_UNDOCUMENTED_SHIFT_PAY - 1u];
    int64_t owed;
    if (!monthcheck_figures(&run->ctx->inputs, month, &run->ctx->figures)) return;
    owed = run->ctx->figures.shift_pay_cents;
    if (owed == 0 && paid == 0) return;
    closetool_put(text, "Shift pay owed by the shifts of ");
    closetool_put_month(text, month);
    closetool_put(text, ": ");
    closetool_put_eur(text, owed);
    closetool_put(text, "; paid as shift pay: ");
    closetool_put_eur(text, paid);
    closetool_put(text, " documented by nothing, ");
    closetool_put_eur(text, owed - paid);
    closetool_put_line(text, " not yet paid or paid otherwise.");
}

static void put_card_income(core_buf_t *text, const closetool_run_t *run, int32_t month) {
    int32_t night, after = eutime_month_next(month);
    int64_t bank = 0, receipts = 0;
    if (run->cardpay == NULL || run->sales == NULL) return;
    for (night = month; night < after; night++) {
        const cardpay_night_t *acquired = cardpay_night(run->cardpay, night);
        const sales_night_t *sold = sales_night(run->sales, night);
        if (acquired != NULL) bank += acquired->amount_cents + acquired->other_cents;
        if (sold != NULL) receipts += sold->card_cents;
    }
    if (bank == 0 && receipts == 0) return;
    closetool_put(text, "Card income received by the bank: ");
    closetool_put_eur(text, bank);
    closetool_put(text, "; card payments on the receipts: ");
    closetool_put_eur(text, receipts);
    closetool_put_line(text, ".");
}

static void put_not_counted(core_buf_t *text, const closetool_run_t *run, int32_t month, const closetool_pnl_t *pnl) {
    const invoices_record_t *record;
    const char *separator = " (invoice ";
    uint32_t invoice;
    int64_t euro = 0;
    if (pnl->not_counted == 0) return;
    closetool_put(text, "Not counted: ");
    closetool_put_count(text, pnl->not_counted, "invoice", "invoices");
    closetool_put(text, " without a euro amount");
    for (invoice = 1; (record = invoices_record(run->invoices, invoice)) != NULL; invoice++) {
        if (!closetool_counted_invoice(run, invoice, month)) continue;
        if (invoices_to_euro(record->net_cents, record->currency, &euro)) continue;
        closetool_put(text, separator);
        core_buf_put_u64(text, invoice);
        separator = ", ";
    }
    closetool_put_line(text, ").");
}

static void put_missing(core_buf_t *text, const void *slice, const char *module) {
    if (slice != NULL) return;
    closetool_put(text, "Not available: ");
    closetool_put(text, module);
    closetool_put_line(text, ".");
}

static void put_missing_modules(core_buf_t *text, const closetool_run_t *run, bool real) {
    put_missing(text, run->fiscal, "fiscal");
    put_missing(text, run->sales, "sales");
    put_missing(text, run->invoices, "invoices");
    put_missing(text, run->recon, "recon");
    put_missing(text, run->book, "bankbook");
    put_missing(text, run->ledger, "ledger");
    if (!real) return;
    put_missing(text, run->ctx->inputs.shifts, "shifts");
    put_missing(text, run->cardpay, "cardpay");
}

bool closetool_put_pnl_notes(core_buf_t *text, closetool_run_t *run, int32_t month, const closetool_pnl_t *pnl,
                             bool real) {
    put_vat_line(text, pnl);
    if (run->invoices != NULL) put_fee_invoices(text, run, month, pnl);
    if (real) put_shift_pay(text, run, month, pnl);
    if (real) put_card_income(text, run, month);
    if (run->invoices != NULL) put_not_counted(text, run, month, pnl);
    put_missing_modules(text, run, real);
    return true;
}
