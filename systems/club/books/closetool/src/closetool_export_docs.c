#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_export.h"

enum { STATEMENTS_SHOWN = 64, PAID_MATCHES = 4 };

static void put_file_head(closetool_csv_t *csv, const closetool_run_t *run, const char *part, uint32_t file) {
    closetool_csv_begin(csv);
    closetool_csv_word(csv, part);
    closetool_csv_next(csv);
    closetool_csv_number(csv, file);
    closetool_csv_next(csv);
    closetool_csv_text(csv, closetool_file_text(run, file, INVOICES_FIELD_DRIVE_ID));
    closetool_csv_next(csv);
    closetool_csv_text(csv, closetool_file_text(run, file, INVOICES_FIELD_PATH));
    closetool_csv_next(csv);
}

static void put_statement_file(closetool_csv_t *csv, const closetool_run_t *run, const bankbook_statement_t *held,
                               int32_t month, bool source) {
    uint32_t file = source ? held->source_file : held->file;
    if (file == 0) return;
    put_file_head(csv, run, "bank", file);
    closetool_put(csv->page.text, "01-bank/");
    closetool_put_account_label(csv->page.text, run, held->account);
    core_buf_put_char(csv->page.text, '-');
    closetool_put_month(csv->page.text, month);
    closetool_put(csv->page.text, "-s");
    core_buf_put_u64(csv->page.text, held->statement);
    if (source) closetool_put(csv->page.text, "-source");
    core_buf_put_char(csv->page.text, '.');
    closetool_put_extension(csv->page.text, run, file);
    closetool_csv_end(csv);
}

static void statement_files(closetool_csv_t *csv, const closetool_run_t *run, int32_t month) {
    uint16_t statements[STATEMENTS_SHOWN];
    int32_t last = eutime_month_next(month) - 1;
    uint8_t account;
    size_t count, position;
    for (account = 1; bankbook_account(run->book, account) != NULL; account++) {
        count = bankbook_statements_of(run->book, account, month, last, statements, STATEMENTS_SHOWN);
        for (position = 0; position < count && position < STATEMENTS_SHOWN; position++) {
            const bankbook_statement_t *held = bankbook_statement(run->book, statements[position]);
            if (held == NULL || held->void_reason != 0) continue;
            put_statement_file(csv, run, held, month, false);
            put_statement_file(csv, run, held, month, true);
        }
    }
}

static void fiscal_files(closetool_csv_t *csv, const closetool_run_t *run, int32_t month) {
    uint32_t position;
    for (position = 0; position < run->fiscal->n_reports && position < FISCAL_REPORTS_CAP; position++) {
        const fiscal_report_t *report = &run->fiscal->reports[position];
        if (report->month_day != month || report->source != FISCAL_SOURCE_PRINTED || report->file == 0) continue;
        put_file_head(csv, run, "fiscal", report->file);
        closetool_put(csv->page.text, "02-fiscal/");
        closetool_put_device_label(csv->page.text, run, report->device);
        core_buf_put_char(csv->page.text, '-');
        closetool_put(csv->page.text, closetool_kind_word(report->kind));
        core_buf_put_char(csv->page.text, '-');
        closetool_put_month(csv->page.text, month);
        core_buf_put_char(csv->page.text, '.');
        closetool_put_extension(csv->page.text, run, report->file);
        closetool_csv_end(csv);
    }
}

void closetool_export_files(closetool_run_t *run, int32_t month, closetool_csv_t *csv) {
    uint32_t invoice;
    closetool_put_line(csv->page.text, "part;file_id;drive_id;source_path;target_name");
    if (run->book != NULL) statement_files(csv, run, month);
    if (run->fiscal != NULL) fiscal_files(csv, run, month);
    if (run->invoices == NULL) return;
    for (invoice = 1; invoices_record(run->invoices, invoice) != NULL; invoice++) {
        if (!closetool_counted_invoice(run, invoice, month)) continue;
        put_file_head(csv, run, "purchases", invoice);
        closetool_put_invoice_target(csv->page.text, run, invoice);
        closetool_csv_end(csv);
    }
}

static bool paid_by_money(closetool_csv_t *csv, const closetool_run_t *run, uint32_t invoice) {
    uint32_t matches[PAID_MATCHES];
    size_t count, position;
    if (run->recon == NULL) return false;
    count = recon_matches_of(run->recon, RECON_INVOICE, invoice, matches, PAID_MATCHES);
    for (position = 0; position < count; position++) {
        const recon_match_t *record = recon_match(run->recon, matches[position]);
        const recon_member_rec_t *money;
        if (record == NULL || record->first == 0 || record->first > run->recon->n_members) continue;
        money = &run->recon->members[record->first - 1u];
        if (money->kind != RECON_LINE && money->kind != RECON_CASH) continue;
        closetool_csv_word(csv, money->kind == RECON_LINE ? "bank" : "cash");
        closetool_csv_next(csv);
        closetool_csv_number(csv, money->ref);
        return true;
    }
    return false;
}

static void put_paid(closetool_csv_t *csv, const closetool_run_t *run, uint32_t invoice,
                     const invoices_record_t *record) {
    static const char *const paid_words[] = {"", "request", "cash", "elsewhere"};
    if (paid_by_money(csv, run, invoice)) return;
    closetool_csv_word(csv, record->paid_by < 4u ? paid_words[record->paid_by] : "");
    closetool_csv_next(csv);
    if (record->paid_by == INVOICES_PAID_BY_REQUEST || record->paid_by == INVOICES_PAID_BY_LEDGER) {
        closetool_csv_number(csv, record->paid_ref);
    }
}

static void put_names(closetool_csv_t *csv, const closetool_run_t *run, uint32_t invoice,
                      const invoices_record_t *record) {
    core_str_t eik;
    eik.ptr = record->eik;
    eik.len = closetool_bounded(record->eik, sizeof record->eik);
    closetool_csv_text(csv, closetool_file_text(run, invoice, INVOICES_FIELD_SUPPLIER));
    closetool_csv_next(csv);
    closetool_csv_text(csv, eik);
    closetool_csv_next(csv);
    closetool_csv_text(csv, closetool_file_text(run, invoice, INVOICES_FIELD_VAT_NO));
    closetool_csv_next(csv);
    closetool_csv_text(csv, invoices_kind_name(record->kind));
    closetool_csv_next(csv);
}

static void put_amounts(closetool_csv_t *csv, const closetool_run_t *run, uint32_t invoice,
                        const invoices_record_t *record) {
    int64_t euro = 0;
    closetool_csv_amount(csv, record->net_cents);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, record->vat_cents);
    closetool_csv_next(csv);
    closetool_csv_amount(csv, record->gross_cents);
    closetool_csv_next(csv);
    closetool_csv_text(csv, invoices_currency_code(record->currency));
    closetool_csv_next(csv);
    if (invoices_to_euro(record->gross_cents, record->currency, &euro)) {
        euro = invoices_gross_cents(run->invoices, invoice);
        closetool_csv_amount(csv, euro);
        csv->in_cents += euro;
    }
    closetool_csv_next(csv);
}

static void put_purchase(closetool_csv_t *csv, const closetool_run_t *run, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(run->invoices, invoice);
    uint8_t class_kind = closetool_invoice_class(run, record);
    closetool_csv_begin(csv);
    closetool_csv_number(csv, invoice);
    closetool_csv_next(csv);
    closetool_put_invoice_target(csv->page.text, run, invoice);
    closetool_csv_next(csv);
    closetool_csv_text(csv, closetool_file_text(run, invoice, INVOICES_FIELD_NUMBER));
    closetool_csv_next(csv);
    closetool_csv_date(csv, record->issued_day);
    closetool_csv_next(csv);
    closetool_csv_date(csv, record->tax_day);
    closetool_csv_next(csv);
    closetool_csv_date(csv, record->due_day);
    closetool_csv_next(csv);
    put_names(csv, run, invoice, record);
    put_amounts(csv, run, invoice, record);
    put_paid(csv, run, invoice, record);
    closetool_csv_next(csv);
    if (class_kind != MONTHEND_CLASS_NONE) closetool_csv_text(csv, monthend_class_name(class_kind));
    closetool_csv_end(csv);
}

void closetool_export_purchases(closetool_run_t *run, int32_t month, closetool_csv_t *csv) {
    uint32_t invoice;
    closetool_put_line(csv->page.text, "invoice_id;target_name;number;issue_date;tax_date;due_date;supplier;eik;"
                                       "vat_number;kind;net;vat;gross;currency;gross_eur;paid_by;paid_ref;class");
    if (run->invoices == NULL) return;
    for (invoice = 1; invoices_record(run->invoices, invoice) != NULL; invoice++) {
        if (closetool_counted_invoice(run, invoice, month)) put_purchase(csv, run, invoice);
    }
}
