#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices_lines/invoices_lines.h"

static uint32_t invoices_lines_bit(uint8_t field) {
    return 1u << (field - 1u);
}

static uint32_t invoices_lines_missing_if(bool missing, uint8_t field) {
    return missing ? invoices_lines_bit(field) : 0u;
}

static uint32_t invoices_lines_missing_fields(const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    bool no_iban = money_invoices_code(world->invoices, invoice, INVOICES_FIELD_IBAN).len == 0;
    uint32_t missing = 0;
    missing |= invoices_lines_missing_if(invoices_lines_text(world, invoice, INVOICES_FIELD_SUPPLIER).len == 0, INVOICES_FIELD_SUPPLIER);
    missing |= invoices_lines_missing_if(money_invoices_code(world->invoices, invoice, INVOICES_FIELD_EIK).len == 0, INVOICES_FIELD_EIK);
    missing |= invoices_lines_missing_if(invoices_lines_text(world, invoice, INVOICES_FIELD_NUMBER).len == 0, INVOICES_FIELD_NUMBER);
    missing |= invoices_lines_missing_if(record->issued_day == 0, MONEY_INVOICES_FIELD_ISSUED);
    missing |= invoices_lines_missing_if(record->gross_cents == 0, MONEY_INVOICES_FIELD_GROSS);
    missing |= invoices_lines_missing_if(record->currency == 0, MONEY_INVOICES_FIELD_CURRENCY);
    missing |= invoices_lines_missing_if(record->method == INVOICES_METHOD_BANK && no_iban, INVOICES_FIELD_IBAN);
    return missing;
}

static void invoices_lines_put_fields_line(rows *builder, const char *before, uint32_t fields, const char *after) {
    rows_literal(builder, before);
    invoices_lines_put_field_names(builder, fields);
    rows_literal(builder, after);
}

static void invoices_lines_put_code_line(rows *builder, const char *before, core_str_t code, const char *after) {
    rows_literal(builder, before);
    invoices_lines_put_user(builder, code);
    rows_literal(builder, after);
}

static void invoices_lines_put_totals_line(rows *builder, const money_invoices_record *record) {
    rows_literal(builder, "Check: net ");
    invoices_lines_put_amount(builder, record->net_cents, record->currency, false);
    rows_literal(builder, " + VAT ");
    invoices_lines_put_amount(builder, record->vat_cents, record->currency, false);
    rows_literal(builder, " is ");
    invoices_lines_put_amount(builder, (int64_t)record->net_cents + record->vat_cents, record->currency, false);
    rows_literal(builder, ", not the gross ");
    invoices_lines_put_amount(builder, record->gross_cents, record->currency, false);
    rows_literal(builder, ".\n");
}

static void invoices_lines_put_twin_line(rows *builder, uint32_t twin) {
    rows_literal(builder, "Check: invoice ");
    invoices_lines_put_id(builder, twin);
    rows_literal(builder, " has the same supplier EIK and number; one of them is probably a second scan: mark it "
                          "with mark_not_an_invoice.\n");
}

static void invoices_lines_put_code_checks(rows *builder, const invoices_lines_world *world, uint32_t invoice, uint32_t problems) {
    if ((problems & MONEY_INVOICES_PROBLEM_EIK_CHECK) != 0) {
        invoices_lines_put_code_line(builder, "Check: the EIK ", money_invoices_code(world->invoices, invoice, INVOICES_FIELD_EIK),
                                " fails its check digit.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_IBAN_CHECK) != 0) {
        invoices_lines_put_code_line(builder, "Check: the IBAN ", money_invoices_code(world->invoices, invoice, INVOICES_FIELD_IBAN),
                                " fails its check digits; it cannot be paid by bank until corrected.\n");
    }
}

void invoices_lines_put_checks(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    uint32_t problems = money_invoices_problems(world->invoices, invoice);
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (record == NULL) return;
    if ((problems & MONEY_INVOICES_PROBLEM_REVIEW) != 0) {
        invoices_lines_put_fields_line(builder, "Check: the reader asks a person to check ", record->review,
                                  "; correct_invoice with the right value (also the same value) clears this.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_MISSING) != 0) {
        invoices_lines_put_fields_line(builder, "Check: ", invoices_lines_missing_fields(world, invoice), " not read.\n");
    }
    invoices_lines_put_code_checks(builder, world, invoice, problems);
    if ((problems & MONEY_INVOICES_PROBLEM_TOTALS) != 0) invoices_lines_put_totals_line(builder, record);
    if ((problems & MONEY_INVOICES_PROBLEM_INCOMPLETE) != 0) {
        invoices_lines_put_fields_line(builder, "Check: ", invoices_lines_incomplete_fields(record->text_missing),
                                  " not recorded completely; send the same call again.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_TWIN) != 0) invoices_lines_put_twin_line(builder, money_invoices_twin(world->invoices, invoice));
}

static bool invoices_lines_below_tenth(uint64_t room, uint64_t capacity) {
    return room * INVOICES_LINES_PERCENT < capacity * INVOICES_LINES_NEARLY_FULL_PERCENT;
}

void invoices_lines_put_warning(rows *builder, const invoices_lines_world *world) {
    money_invoices_space space;
    if (!money_invoices_space_of(world->invoices, &space)) return;
    if (!invoices_lines_below_tenth(space.records_free, MONEY_INVOICES_CAP) && !invoices_lines_below_tenth(space.ibans_free, MONEY_INVOICES_IBANS_CAP) &&
        !invoices_lines_below_tenth(space.text_free, MONEY_INVOICES_POOL_BYTES)) {
        return;
    }
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    rows_literal(builder, "Warning: the invoice list is nearly full: room for ");
    invoices_lines_put_count(builder, space.records_free, "more file", "more files");
    rows_literal(builder, ", ");
    invoices_lines_put_count(builder, space.ibans_free, "IBAN", "IBANs");
    rows_literal(builder, " and ");
    invoices_lines_put_count(builder, space.text_free, "byte of text", "bytes of text");
    rows_literal(builder, ".\n");
}

uint32_t invoices_lines_warning_bytes(rows *builder, const invoices_lines_world *world) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    invoices_lines_put_warning(builder, world);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

void invoices_lines_put_iban_warning(rows *builder) {
    rows_literal(builder, "Warning: the IBAN was not recorded: the list of IBANs is full (");
    invoices_lines_put_number(builder, MONEY_INVOICES_IBANS_CAP);
    rows_literal(builder, ").\n");
}
