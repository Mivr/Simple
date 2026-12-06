#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static void view_export_file_head(view_export_csv *csv, const char *part, uint32_t file) {
    const money_invoices_slice *invoices = csv->reads->invoices;
    view_export_csv_begin(csv);
    view_export_csv_word(csv, part);
    view_export_csv_next(csv);
    view_export_csv_number(csv, file);
    view_export_csv_next(csv);
    view_export_csv_text(csv, money_invoices_text_of(invoices, file, INVOICES_FIELD_DRIVE_ID));
    view_export_csv_next(csv);
    view_export_csv_text(csv, money_invoices_text_of(invoices, file, INVOICES_FIELD_PATH));
    view_export_csv_next(csv);
}

static void view_export_statement_file(view_export_csv *csv, const books_bankbook_statement_set *held, bool source) {
    uint32_t file = source ? held->source_file : held->file;
    if (file == 0u) return;
    view_export_file_head(csv, "bank", file);
    rows_literal(csv->builder, "01-bank/");
    view_export_put_account(csv->builder, csv->reads->book, held->account);
    rows_literal(csv->builder, "-");
    words_put_month(csv->builder, VIEW_EXPORT_KEY_DATE, csv->month);
    rows_literal(csv->builder, "-s");
    rows_unsigned(csv->builder, VIEW_EXPORT_KEY_NUMBER, held->statement);
    if (source) rows_literal(csv->builder, "-source");
    rows_literal(csv->builder, ".");
    view_export_put_extension(csv->builder, csv->reads, file);
    view_export_csv_end(csv);
}

static void view_export_statement_files(view_export_csv *csv, bankbook_range range) {
    uint16_t statements[VIEW_EXPORT_STATEMENTS];
    size_t count = bankbook_statements_of(csv->reads->book, &range, statements, VIEW_EXPORT_STATEMENTS);
    for (size_t place = 0; place < count && place < VIEW_EXPORT_STATEMENTS; place++) {
        const books_bankbook_statement_set *held = bankbook_statement(csv->reads->book, statements[place]);
        if (held == NULL || held->void_reason != 0u) continue;
        view_export_statement_file(csv, held, false);
        view_export_statement_file(csv, held, true);
    }
}

static void view_export_fiscal_file(view_export_csv *csv, const books_fiscal_report_set *report) {
    view_export_file_head(csv, "fiscal", report->file);
    rows_literal(csv->builder, "02-fiscal/");
    view_export_put_device(csv->builder, csv->reads->fiscal, report->device);
    rows_literal(csv->builder, "-");
    rows_literal(csv->builder, books_labels_kind_word(report->kind));
    rows_literal(csv->builder, "-");
    words_put_month(csv->builder, VIEW_EXPORT_KEY_DATE, csv->month);
    rows_literal(csv->builder, ".");
    view_export_put_extension(csv->builder, csv->reads, report->file);
    view_export_csv_end(csv);
}

void view_export_files(view_export_csv *csv) {
    const fiscal_book *fiscal = csv->reads->fiscal;
    bankbook_range range = {.from_day = csv->month, .to_day = eutime_month_next(csv->month) - 1};
    view_export_csv_head(csv, "part;file_id;drive_id;source_path;target_name");
    for (uint32_t account = 1; bankbook_account(csv->reads->book, account) != NULL; account++) {
        range.account = (uint8_t)account;
        view_export_statement_files(csv, range);
    }
    for (uint32_t place = 0; place < fiscal->n_reports && place < FISCAL_REPORTS_CAP; place++) {
        const books_fiscal_report_set *report = &fiscal->reports[place];
        if (report->month_day != csv->month || report->source != BOOKS_REPORT_PRINTED || report->file == 0u) continue;
        view_export_fiscal_file(csv, report);
    }
    for (uint32_t invoice = 1; money_invoices_exists(csv->reads->invoices, invoice); invoice++) {
        if (!monthcheck_invoice_counted(csv->reads->invoices, invoice, csv->month)) continue;
        view_export_file_head(csv, "purchases", invoice);
        view_export_put_target(csv->builder, csv->reads, invoice);
        view_export_csv_end(csv);
    }
}
