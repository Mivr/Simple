#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static bool letter_or_digit(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
}

static size_t extension_start(core_str_t path) {
    size_t dot = path.len;
    while (dot > 0u && path.ptr[dot - 1u] != '.' && path.ptr[dot - 1u] != '/') dot--;
    if (dot == 0u || path.ptr[dot - 1u] != '.' || dot == path.len || path.len - dot > VIEW_EXPORT_EXTENSION_MAX) return 0;
    for (size_t place = dot; place < path.len; place++) {
        if (!letter_or_digit(path.ptr[place])) return 0;
    }
    return dot;
}

void model_put_extension(model_text *out, const model_state *state, uint32_t file) {
    static const char *const by_type[] = {"bin", "pdf", "jpg", "xlsx", "docx", "bin"};
    const money_invoices_record *record = money_invoices_record_of(state->invoices, file);
    core_str_t path = money_invoices_text_of(state->invoices, file, INVOICES_FIELD_PATH);
    size_t dot = path.ptr == NULL ? 0u : extension_start(path);
    uint8_t mime = record == NULL ? 0u : record->mime;
    if (dot == 0u) {
        view_export_model_put(out, mime < 6u ? by_type[mime] : "bin");
        return;
    }
    for (size_t place = dot; place < path.len; place++) {
        char byte = path.ptr[place];
        char lowered = byte >= 'A' && byte <= 'Z' ? (char)(byte + ('a' - 'A')) : byte;
        model_put_str(out, (core_str_t){&lowered, 1});
    }
}

core_str_t model_eik(const money_invoices_record *record) {
    size_t length = 0;
    while (length < sizeof record->eik && record->eik[length] != 0) length++;
    return (core_str_t){record->eik, length};
}

void model_put_target(model_text *out, const model_state *state, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(state->invoices, invoice);
    core_str_t number = money_invoices_text_of(state->invoices, invoice, INVOICES_FIELD_NUMBER);
    view_export_model_put(out, "03-purchases/");
    model_put_day(out, record->issued_day);
    view_export_model_put(out, "-");
    model_put_str(out, model_eik(record));
    view_export_model_put(out, "-");
    for (size_t place = 0; place < number.len; place++) {
        if (letter_or_digit(number.ptr[place]) || number.ptr[place] == '-') model_put_str(out, (core_str_t){number.ptr + place, 1});
    }
    view_export_model_put(out, ".");
    model_put_extension(out, state, invoice);
}

static void file_head(model_csv *csv, const char *part, uint32_t file) {
    const money_invoices_slice *invoices = csv->state->invoices;
    model_csv_begin(csv);
    view_export_model_put(csv->out, part);
    model_csv_next(csv);
    model_csv_number(csv, file);
    model_csv_next(csv);
    model_csv_quoted(csv, money_invoices_text_of(invoices, file, INVOICES_FIELD_DRIVE_ID));
    model_csv_next(csv);
    model_csv_quoted(csv, money_invoices_text_of(invoices, file, INVOICES_FIELD_PATH));
    model_csv_next(csv);
}

static void statement_file(model_csv *csv, const books_bankbook_statement_set *held, uint32_t file, bool source) {
    if (file == 0u) return;
    file_head(csv, "bank", file);
    view_export_model_put(csv->out, "01-bank/");
    model_put_account(csv->out, csv->state, held->account);
    view_export_model_put(csv->out, "-");
    view_export_model_put_month(csv->out, csv->month);
    view_export_model_put(csv->out, "-s");
    model_put_number(csv->out, held->statement);
    if (source) view_export_model_put(csv->out, "-source");
    view_export_model_put(csv->out, ".");
    model_put_extension(csv->out, csv->state, file);
    model_csv_end(csv);
}

static void account_files(model_csv *csv, uint8_t account) {
    uint16_t found[VIEW_EXPORT_STATEMENTS];
    bankbook_range range = {.account = account, .from_day = csv->month, .to_day = eutime_month_next(csv->month) - 1};
    size_t count = bankbook_statements_of(csv->state->book, &range, found, VIEW_EXPORT_STATEMENTS);
    for (size_t place = 0; place < count; place++) {
        const books_bankbook_statement_set *held = bankbook_statement(csv->state->book, found[place]);
        if (held == NULL || held->void_reason != 0u) continue;
        statement_file(csv, held, held->file, false);
        statement_file(csv, held, held->source_file, true);
    }
}

static void report_file(model_csv *csv, const books_fiscal_report_set *report) {
    file_head(csv, "fiscal", report->file);
    view_export_model_put(csv->out, "02-fiscal/");
    model_put_device(csv->out, csv->state, report->device);
    view_export_model_put(csv->out, "-");
    view_export_model_put(csv->out, model_kind_word(report->kind));
    view_export_model_put(csv->out, "-");
    view_export_model_put_month(csv->out, csv->month);
    view_export_model_put(csv->out, ".");
    model_put_extension(csv->out, csv->state, report->file);
    model_csv_end(csv);
}

void model_files(model_csv *csv) {
    const fiscal_book *fiscal = csv->state->fiscal;
    model_csv_head(csv, "part;file_id;drive_id;source_path;target_name");
    for (uint32_t account = 1; bankbook_account(csv->state->book, account) != NULL; account++) account_files(csv, (uint8_t)account);
    for (uint32_t place = 0; place < fiscal->n_reports; place++) {
        const books_fiscal_report_set *report = &fiscal->reports[place];
        if (report->month_day == csv->month && report->source == BOOKS_REPORT_PRINTED && report->file != 0u) report_file(csv, report);
    }
    for (uint32_t invoice = 1; money_invoices_exists(csv->state->invoices, invoice); invoice++) {
        if (!monthcheck_invoice_counted(csv->state->invoices, invoice, csv->month)) continue;
        file_head(csv, "purchases", invoice);
        model_put_target(csv->out, csv->state, invoice);
        model_csv_end(csv);
    }
}
