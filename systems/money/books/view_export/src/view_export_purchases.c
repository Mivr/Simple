#include "lib/fmt/euro/euro.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static bool view_export_paid_by_money(view_export_csv *csv, uint32_t invoice) {
    uint32_t matches[VIEW_EXPORT_PAID_MATCHES];
    const recon_matches *book = csv->reads->matches;
    size_t count = recon_matches_of(book, (recon_ref){.ref = invoice, .kind = BOOKS_MEMBER_INVOICE}, matches,
                                    VIEW_EXPORT_PAID_MATCHES);
    for (size_t place = 0; place < count; place++) {
        const recon_member *money = NULL;
        if (recon_members_of(book, matches[place], &money, 1) == 0u) continue;
        if (money->kind != BOOKS_MEMBER_LINE && money->kind != BOOKS_MEMBER_CASH) continue;
        view_export_csv_word(csv, money->kind == BOOKS_MEMBER_LINE ? "bank" : "cash");
        view_export_csv_next(csv);
        view_export_csv_number(csv, money->ref);
        return true;
    }
    return false;
}

static void view_export_put_paid(view_export_csv *csv, uint32_t invoice, const money_invoices_record *record) {
    static const char *const paid_words[] = {"", "request", "cash", "elsewhere"};
    if (view_export_paid_by_money(csv, invoice)) return;
    view_export_csv_word(csv, record->paid_by < 4u ? paid_words[record->paid_by] : "");
    view_export_csv_next(csv);
    if (record->paid_by == INVOICES_PAID_BY_REQUEST || record->paid_by == INVOICES_PAID_BY_LEDGER) {
        view_export_csv_number(csv, record->paid_ref);
    }
}

static void view_export_put_names(view_export_csv *csv, uint32_t invoice, const money_invoices_record *record) {
    const money_invoices_slice *invoices = csv->reads->invoices;
    view_export_csv_text(csv, money_invoices_text_of(invoices, invoice, INVOICES_FIELD_SUPPLIER));
    view_export_csv_next(csv);
    view_export_csv_text(csv, view_export_eik_of(record));
    view_export_csv_next(csv);
    view_export_csv_text(csv, money_invoices_text_of(invoices, invoice, INVOICES_FIELD_VAT_NO));
    view_export_csv_next(csv);
    view_export_csv_text(csv, books_labels_invoice_kind_word(record->kind));
    view_export_csv_next(csv);
}

static void view_export_put_amounts(view_export_csv *csv, uint32_t invoice, const money_invoices_record *record) {
    int64_t euro = 0;
    view_export_csv_amount(csv, record->net_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, record->vat_cents);
    view_export_csv_next(csv);
    view_export_csv_amount(csv, record->gross_cents);
    view_export_csv_next(csv);
    view_export_csv_text(csv, words_currency_code(record->currency));
    view_export_csv_next(csv);
    if (euro_from_cents(record->gross_cents, record->currency, &euro)) {
        euro = money_invoices_gross_cents(csv->reads->invoices, invoice);
        view_export_csv_amount(csv, euro);
        csv->in_cents += euro;
    }
    view_export_csv_next(csv);
}

static void view_export_put_dates(view_export_csv *csv, uint32_t invoice, const money_invoices_record *record) {
    view_export_csv_text(csv, money_invoices_text_of(csv->reads->invoices, invoice, INVOICES_FIELD_NUMBER));
    view_export_csv_next(csv);
    view_export_csv_date(csv, record->issued_day);
    view_export_csv_next(csv);
    view_export_csv_date(csv, record->tax_day);
    view_export_csv_next(csv);
    view_export_csv_date(csv, record->due_day);
    view_export_csv_next(csv);
}

static void view_export_put_purchase(view_export_csv *csv, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(csv->reads->invoices, invoice);
    uint8_t class_kind = view_export_class_of(csv->reads, record);
    view_export_csv_begin(csv);
    view_export_csv_number(csv, invoice);
    view_export_csv_next(csv);
    view_export_put_target(csv->builder, csv->reads, invoice);
    view_export_csv_next(csv);
    view_export_put_dates(csv, invoice, record);
    view_export_put_names(csv, invoice, record);
    view_export_put_amounts(csv, invoice, record);
    view_export_put_paid(csv, invoice, record);
    view_export_csv_next(csv);
    if (class_kind != BOOKS_CLASS_NONE) view_export_csv_text(csv, monthend_class_name(class_kind));
    view_export_csv_end(csv);
}

void view_export_purchases(view_export_csv *csv) {
    view_export_csv_head(csv, "invoice_id;target_name;number;issue_date;tax_date;due_date;supplier;eik;"
                              "vat_number;kind;net;vat;gross;currency;gross_eur;paid_by;paid_ref;class");
    for (uint32_t invoice = 1; money_invoices_exists(csv->reads->invoices, invoice); invoice++) {
        if (monthcheck_invoice_counted(csv->reads->invoices, invoice, csv->month)) view_export_put_purchase(csv, invoice);
    }
}
