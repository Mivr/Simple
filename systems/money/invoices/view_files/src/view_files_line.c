#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/invoices/view_files/src/view_files_glue.h"

static void view_files_put_file_head(rows *builder, const view_files_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    rows_literal(builder, "invoice ");
    view_files_put_id(builder, invoice);
    rows_literal(builder, " | found ");
    view_files_put_time(builder, record->seen_utc);
    rows_literal(builder, " | ");
    view_files_put_state(builder, subject, invoice);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_FILES_KEY_TEXT, view_files_mime_name(record->mime));
    rows_literal(builder, " | ");
    rows_unsigned(builder, VIEW_FILES_KEY_SIZE, record->size);
    rows_literal(builder, " bytes | md5 ");
    view_files_put_hex(builder, record->checksum, INVOICES_CHECKSUM_BYTES);
}

void view_files_put_file_line(rows *builder, const view_files_subject *subject, uint32_t invoice) {
    if (money_invoices_record_of(subject->invoices, invoice) == NULL) return;
    rows_begin(builder, VIEW_FILES_SHAPE_LINE);
    view_files_put_file_head(builder, subject, invoice);
    rows_literal(builder, " | Drive file ");
    view_files_put_text_field(builder, subject, (view_files_ref){.invoice = invoice, .field = INVOICES_FIELD_DRIVE_ID}, "(none)");
    rows_literal(builder, " | ");
    view_files_put_text_field(builder, subject, (view_files_ref){.invoice = invoice, .field = INVOICES_FIELD_PATH}, "(none)");
    rows_literal(builder, "\n");
}

static void view_files_put_gross(rows *builder, const money_invoices_record *record) {
    if (record->gross_cents == 0) {
        rows_literal(builder, "gross not read");
        return;
    }
    view_files_put_amount(builder, record->gross_cents, record->currency, true);
}

static void view_files_put_head(rows *builder, const view_files_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    rows_literal(builder, "invoice ");
    view_files_put_id(builder, invoice);
    rows_literal(builder, " | ");
    if (record->issued_day == 0) rows_literal(builder, "found ");
    view_files_put_date(builder, money_invoices_date(subject->invoices, invoice));
    rows_literal(builder, " | ");
    view_files_put_text_field(builder, subject, (view_files_ref){.invoice = invoice, .field = INVOICES_FIELD_SUPPLIER},
                             "(supplier not read)");
    rows_literal(builder, " | EIK ");
    view_files_put_code(builder, subject, invoice, INVOICES_FIELD_EIK);
    rows_literal(builder, " | no ");
    view_files_put_text_field(builder, subject, (view_files_ref){.invoice = invoice, .field = INVOICES_FIELD_NUMBER}, "none");
    rows_literal(builder, " | ");
    view_files_put_gross(builder, record);
}

static void view_files_put_tail(rows *builder, const view_files_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    core_str_t iban = money_invoices_code(subject->invoices, invoice, INVOICES_FIELD_IBAN);
    uint16_t check = money_invoices_check_fields(subject->invoices, invoice);
    uint32_t twin = money_invoices_twin(subject->invoices, invoice);
    rows_literal(builder, " | ");
    view_files_put_or(builder, view_files_method_name(record->method), false, "method not printed");
    rows_literal(builder, " | IBAN ");
    view_files_put_code(builder, subject, invoice, INVOICES_FIELD_IBAN);
    if (iban.len > 0 && !argcode_iban_valid(iban)) rows_literal(builder, " (fails its check)");
    rows_literal(builder, " | ");
    view_files_put_pay(builder, subject, invoice);
    if (check != 0) {
        rows_literal(builder, " | check: ");
        view_files_put_field_names(builder, check);
    }
    if (twin == 0) return;
    rows_literal(builder, " | possible duplicate of invoice ");
    view_files_put_id(builder, twin);
}

void view_files_put_invoice_line(rows *builder, const view_files_subject *subject, uint32_t invoice) {
    if (money_invoices_state_of(subject->invoices, invoice) != INVOICES_READ) {
        view_files_put_file_line(builder, subject, invoice);
        return;
    }
    rows_begin(builder, VIEW_FILES_SHAPE_LINE);
    view_files_put_head(builder, subject, invoice);
    rows_literal(builder, " | ");
    view_files_put_due(builder, subject, invoice);
    view_files_put_tail(builder, subject, invoice);
    rows_literal(builder, "\n");
}
