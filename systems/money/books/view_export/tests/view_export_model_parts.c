#include "lib/fmt/euro/euro.h"
#include "lib/view/words/words.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static void put_rate(model_csv *csv, uint16_t rate) {
    model_csv_number(csv, rate / 100u);
    view_export_model_put(csv->out, ".");
    model_csv_number(csv, rate % 100u / 10u);
    model_csv_number(csv, rate % 10u);
}

static void put_device_head(model_csv *csv, const books_fiscal_device_set *record, const books_fiscal_report_set *report) {
    view_export_model_put(csv->out, model_register_word(record->register_kind));
    model_csv_next(csv);
    model_put_device(csv->out, csv->state, report->device);
    model_csv_next(csv);
    view_export_model_put(csv->out, model_vendor_word(record->vendor));
    model_csv_next(csv);
    model_put_str(csv->out, (core_str_t){record->serial, record->serial_len < BOOKS_SERIAL_MAX ? record->serial_len : BOOKS_SERIAL_MAX});
    model_csv_next(csv);
    view_export_model_put(csv->out, model_kind_word(report->kind));
    model_csv_next(csv);
    view_export_model_put(csv->out, report->source == BOOKS_REPORT_ZSUM ? "zsum" : "printed");
    model_csv_next(csv);
    model_csv_quoted(csv, words_currency_code(report->currency));
    model_csv_next(csv);
    model_csv_number(csv, report->first_z);
    model_csv_next(csv);
    model_csv_number(csv, report->last_z);
    model_csv_next(csv);
    model_csv_number(csv, report->z_count);
    model_csv_next(csv);
}

static void put_figures(model_csv *csv, const books_fiscal_report_set *report) {
    bool vat = report->kind == BOOKS_REPORT_VAT;
    if (!vat) model_csv_empty(csv, 9);
    for (size_t index = 0; index < (vat ? 4u : 5u); index++) {
        model_csv_cents(csv, report->amounts[index]);
        model_csv_next(csv);
    }
    if (!vat) return;
    for (size_t index = 0; index < 4u; index++) {
        put_rate(csv, report->rates[index]);
        model_csv_next(csv);
    }
    model_csv_cents(csv, report->amounts[4]);
    model_csv_empty(csv, 6);
}

static void put_receipts(model_csv *csv, const books_fiscal_device_set *record) {
    fiscal_expected expected;
    if (record->mirror != BOOKS_MIRROR_POS || !fiscal_expected_of(csv->state->sales, record->register_kind, csv->month, &expected)) {
        model_csv_empty(csv, 4);
        return;
    }
    model_csv_cents(csv, expected.cash_cents);
    model_csv_next(csv);
    model_csv_cents(csv, expected.card_cents);
    model_csv_next(csv);
    model_csv_cents(csv, expected.other_cents);
    model_csv_next(csv);
    model_csv_cents(csv, expected.tip_cents);
    model_csv_next(csv);
    model_csv_cents(csv, expected.refund_cents);
}

void model_fiscal(model_csv *csv) {
    const fiscal_book *fiscal = csv->state->fiscal;
    model_csv_head(csv, "register;device;vendor;serial;kind;source;currency;first_z;last_z;z_count;group_a;group_b;group_v;"
                        "group_g;rate_a;rate_b;rate_v;rate_g;vat;cash;card;other;total;storno;receipts_cash;receipts_card;"
                        "receipts_other;receipts_tips;receipts_refunds");
    for (uint32_t place = 0; place < fiscal->n_reports; place++) {
        const books_fiscal_report_set *report = &fiscal->reports[place];
        const books_fiscal_device_set *record = fiscal_device(fiscal, report->device);
        if (report->month_day != csv->month || record == NULL) continue;
        model_csv_begin(csv);
        put_device_head(csv, record, report);
        put_figures(csv, report);
        put_receipts(csv, record);
        model_csv_end(csv);
    }
}

static void put_paid(model_csv *csv, uint32_t invoice, const money_invoices_record *record) {
    static const char *const words[] = {"", "request", "cash", "elsewhere"};
    uint32_t found[VIEW_EXPORT_PAID_MATCHES];
    size_t count = recon_matches_of(csv->state->matches, (recon_ref){.ref = invoice, .kind = BOOKS_MEMBER_INVOICE}, found,
                                    VIEW_EXPORT_PAID_MATCHES);
    for (size_t place = 0; place < count; place++) {
        const recon_member *money = NULL;
        if (recon_members_of(csv->state->matches, found[place], &money, 1) == 0u) continue;
        if (money->kind != BOOKS_MEMBER_LINE && money->kind != BOOKS_MEMBER_CASH) continue;
        view_export_model_put(csv->out, money->kind == BOOKS_MEMBER_LINE ? "bank;" : "cash;");
        model_csv_number(csv, money->ref);
        return;
    }
    view_export_model_put(csv->out, record->paid_by < 4u ? words[record->paid_by] : "");
    model_csv_next(csv);
    if (record->paid_by == INVOICES_PAID_BY_REQUEST || record->paid_by == INVOICES_PAID_BY_LEDGER) model_csv_number(csv, record->paid_ref);
}

static void put_texts(model_csv *csv, uint32_t invoice, const money_invoices_record *record) {
    static const char *const kinds[] = {"", "invoice", "credit_note", "debit_note", "proforma"};
    const money_invoices_slice *invoices = csv->state->invoices;
    model_csv_quoted(csv, money_invoices_text_of(invoices, invoice, INVOICES_FIELD_NUMBER));
    model_csv_next(csv);
    model_csv_date(csv, record->issued_day);
    model_csv_next(csv);
    model_csv_date(csv, record->tax_day);
    model_csv_next(csv);
    model_csv_date(csv, record->due_day);
    model_csv_next(csv);
    model_csv_quoted(csv, money_invoices_text_of(invoices, invoice, INVOICES_FIELD_SUPPLIER));
    model_csv_next(csv);
    model_csv_quoted(csv, model_eik(record));
    model_csv_next(csv);
    model_csv_quoted(csv, money_invoices_text_of(invoices, invoice, INVOICES_FIELD_VAT_NO));
    model_csv_next(csv);
    view_export_model_put(csv->out, record->kind < 5u ? kinds[record->kind] : "");
    model_csv_next(csv);
}

static void put_amounts(model_csv *csv, const money_invoices_record *record) {
    int64_t euro = 0;
    model_csv_cents(csv, record->net_cents);
    model_csv_next(csv);
    model_csv_cents(csv, record->vat_cents);
    model_csv_next(csv);
    model_csv_cents(csv, record->gross_cents);
    model_csv_next(csv);
    model_csv_quoted(csv, words_currency_code(record->currency));
    model_csv_next(csv);
    if (euro_from_cents(record->gross_cents, record->currency, &euro)) {
        if (record->kind == INVOICES_KIND_CREDIT_NOTE && euro > 0) euro = -euro;
        model_csv_cents(csv, euro);
        csv->in_cents += euro;
    }
    model_csv_next(csv);
}

void model_purchases(model_csv *csv) {
    static const char *const classes[] = {"none", "stock", "rent", "utilities", "security", "services", "marketing", "equipment",
                                          "fees", "other"};
    model_csv_head(csv, "invoice_id;target_name;number;issue_date;tax_date;due_date;supplier;eik;vat_number;kind;net;vat;gross;"
                        "currency;gross_eur;paid_by;paid_ref;class");
    for (uint32_t invoice = 1; money_invoices_exists(csv->state->invoices, invoice); invoice++) {
        const money_invoices_record *record = money_invoices_record_of(csv->state->invoices, invoice);
        uint8_t class_kind;
        if (!monthcheck_invoice_counted(csv->state->invoices, invoice, csv->month)) continue;
        class_kind = monthend_class_held(csv->state->months, model_eik(record));
        model_csv_begin(csv);
        model_csv_number(csv, invoice);
        model_csv_next(csv);
        model_put_target(csv->out, csv->state, invoice);
        model_csv_next(csv);
        put_texts(csv, invoice, record);
        put_amounts(csv, record);
        put_paid(csv, invoice, record);
        model_csv_next(csv);
        if (class_kind != BOOKS_CLASS_NONE && class_kind <= BOOKS_CLASS_MAX) view_export_model_put(csv->out, classes[class_kind]);
        model_csv_end(csv);
    }
}
