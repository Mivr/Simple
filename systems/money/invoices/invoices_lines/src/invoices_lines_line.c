#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/invoices/invoices_lines/invoices_lines.h"

static void invoices_lines_put_file_head(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    rows_literal(builder, "invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, " | found ");
    invoices_lines_put_time(builder, record->seen_utc);
    rows_literal(builder, " | ");
    invoices_lines_put_state(builder, world, invoice);
    rows_literal(builder, " | ");
    rows_text(builder, INVOICES_LINES_KEY_TEXT, invoices_lines_mime_name(record->mime));
    rows_literal(builder, " | ");
    rows_unsigned(builder, INVOICES_LINES_KEY_SIZE, record->size);
    rows_literal(builder, " bytes | md5 ");
    invoices_lines_put_hex(builder, record->checksum, INVOICES_CHECKSUM_BYTES);
}

void invoices_lines_put_file_line(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    if (money_invoices_record_of(world->invoices, invoice) == NULL) return;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_file_head(builder, world, invoice);
    rows_literal(builder, " | Drive file ");
    invoices_lines_put_text_field(builder, world, (invoices_lines_ref){.invoice = invoice, .field = INVOICES_FIELD_DRIVE_ID}, "(none)");
    rows_literal(builder, " | ");
    invoices_lines_put_text_field(builder, world, (invoices_lines_ref){.invoice = invoice, .field = INVOICES_FIELD_PATH}, "(none)");
    rows_literal(builder, "\n");
}

static void invoices_lines_put_gross(rows *builder, const money_invoices_record *record) {
    if (record->gross_cents == 0) {
        rows_literal(builder, "gross not read");
        return;
    }
    invoices_lines_put_amount(builder, record->gross_cents, record->currency, true);
}

static void invoices_lines_put_head(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    rows_literal(builder, "invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, " | ");
    if (record->issued_day == 0) rows_literal(builder, "found ");
    invoices_lines_put_date(builder, money_invoices_date(world->invoices, invoice));
    rows_literal(builder, " | ");
    invoices_lines_put_text_field(builder, world, (invoices_lines_ref){.invoice = invoice, .field = INVOICES_FIELD_SUPPLIER},
                             "(supplier not read)");
    rows_literal(builder, " | EIK ");
    invoices_lines_put_code(builder, world, invoice, INVOICES_FIELD_EIK);
    rows_literal(builder, " | no ");
    invoices_lines_put_text_field(builder, world, (invoices_lines_ref){.invoice = invoice, .field = INVOICES_FIELD_NUMBER}, "none");
    rows_literal(builder, " | ");
    invoices_lines_put_gross(builder, record);
}

static void invoices_lines_put_tail(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    core_str_t iban = money_invoices_code(world->invoices, invoice, INVOICES_FIELD_IBAN);
    uint16_t check = money_invoices_check_fields(world->invoices, invoice);
    uint32_t twin = money_invoices_twin(world->invoices, invoice);
    rows_literal(builder, " | ");
    invoices_lines_put_or(builder, invoices_lines_method_name(record->method), false, "method not printed");
    rows_literal(builder, " | IBAN ");
    invoices_lines_put_code(builder, world, invoice, INVOICES_FIELD_IBAN);
    if (iban.len > 0 && !argcode_iban_valid(iban)) rows_literal(builder, " (fails its check)");
    rows_literal(builder, " | ");
    invoices_lines_put_pay(builder, world, invoice);
    if (check != 0) {
        rows_literal(builder, " | check: ");
        invoices_lines_put_field_names(builder, check);
    }
    if (twin == 0) return;
    rows_literal(builder, " | possible duplicate of invoice ");
    invoices_lines_put_id(builder, twin);
}

void invoices_lines_put_invoice_line(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    if (money_invoices_state_of(world->invoices, invoice) != INVOICES_READ) {
        invoices_lines_put_file_line(builder, world, invoice);
        return;
    }
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    invoices_lines_put_head(builder, world, invoice);
    rows_literal(builder, " | ");
    invoices_lines_put_due(builder, world, invoice);
    invoices_lines_put_tail(builder, world, invoice);
    rows_literal(builder, "\n");
}
