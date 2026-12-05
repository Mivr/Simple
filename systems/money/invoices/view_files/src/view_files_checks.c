#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

static uint32_t view_files_bit(uint8_t field) {
    return 1u << (field - 1u);
}

static uint32_t view_files_missing_if(bool missing, uint8_t field) {
    return missing ? view_files_bit(field) : 0u;
}

static uint32_t view_files_missing_fields(const view_files_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    bool no_iban = money_invoices_code(subject->invoices, invoice, INVOICES_FIELD_IBAN).len == 0;
    uint32_t missing = 0;
    missing |= view_files_missing_if(view_files_text(subject, invoice, INVOICES_FIELD_SUPPLIER).len == 0, INVOICES_FIELD_SUPPLIER);
    missing |= view_files_missing_if(money_invoices_code(subject->invoices, invoice, INVOICES_FIELD_EIK).len == 0, INVOICES_FIELD_EIK);
    missing |= view_files_missing_if(view_files_text(subject, invoice, INVOICES_FIELD_NUMBER).len == 0, INVOICES_FIELD_NUMBER);
    missing |= view_files_missing_if(record->issued_day == 0, MONEY_INVOICES_FIELD_ISSUED);
    missing |= view_files_missing_if(record->gross_cents == 0, MONEY_INVOICES_FIELD_GROSS);
    missing |= view_files_missing_if(record->currency == 0, MONEY_INVOICES_FIELD_CURRENCY);
    missing |= view_files_missing_if(record->method == INVOICES_METHOD_BANK && no_iban, INVOICES_FIELD_IBAN);
    return missing;
}

static void view_files_put_fields_line(rows *builder, const char *before, uint32_t fields, const char *after) {
    rows_literal(builder, before);
    view_files_put_field_names(builder, fields);
    rows_literal(builder, after);
}

static void view_files_put_code_line(rows *builder, const char *before, core_str_t code, const char *after) {
    rows_literal(builder, before);
    view_files_put_user(builder, code);
    rows_literal(builder, after);
}

static void view_files_put_totals_line(rows *builder, const money_invoices_record *record) {
    rows_literal(builder, "Check: net ");
    view_files_put_amount(builder, record->net_cents, record->currency, false);
    rows_literal(builder, " + VAT ");
    view_files_put_amount(builder, record->vat_cents, record->currency, false);
    rows_literal(builder, " is ");
    view_files_put_amount(builder, (int64_t)record->net_cents + record->vat_cents, record->currency, false);
    rows_literal(builder, ", not the gross ");
    view_files_put_amount(builder, record->gross_cents, record->currency, false);
    rows_literal(builder, ".\n");
}

static void view_files_put_twin_line(rows *builder, uint32_t twin) {
    rows_literal(builder, "Check: invoice ");
    view_files_put_id(builder, twin);
    rows_literal(builder, " has the same supplier EIK and number; one of them is probably a second scan: mark it "
                          "with mark_not_an_invoice.\n");
}

static void view_files_put_code_checks(rows *builder, const view_files_subject *subject, uint32_t invoice, uint32_t problems) {
    if ((problems & MONEY_INVOICES_PROBLEM_EIK_CHECK) != 0) {
        view_files_put_code_line(builder, "Check: the EIK ", money_invoices_code(subject->invoices, invoice, INVOICES_FIELD_EIK),
                                " fails its check digit.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_IBAN_CHECK) != 0) {
        view_files_put_code_line(builder, "Check: the IBAN ", money_invoices_code(subject->invoices, invoice, INVOICES_FIELD_IBAN),
                                " fails its check digits; it cannot be paid by bank until corrected.\n");
    }
}

void view_files_put_checks(rows *builder, const view_files_subject *subject, uint32_t invoice) {
    uint32_t problems = money_invoices_problems(subject->invoices, invoice);
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    if (record == NULL) return;
    if ((problems & MONEY_INVOICES_PROBLEM_REVIEW) != 0) {
        view_files_put_fields_line(builder, "Check: the reader asks a person to check ", record->review,
                                  "; correct_invoice with the right value (also the same value) clears this.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_MISSING) != 0) {
        view_files_put_fields_line(builder, "Check: ", view_files_missing_fields(subject, invoice), " not read.\n");
    }
    view_files_put_code_checks(builder, subject, invoice, problems);
    if ((problems & MONEY_INVOICES_PROBLEM_TOTALS) != 0) view_files_put_totals_line(builder, record);
    if ((problems & MONEY_INVOICES_PROBLEM_INCOMPLETE) != 0) {
        view_files_put_fields_line(builder, "Check: ", view_files_incomplete_fields(record->text_missing),
                                  " not recorded completely; send the same call again.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_TWIN) != 0) view_files_put_twin_line(builder, money_invoices_twin(subject->invoices, invoice));
}

static bool view_files_below_tenth(uint64_t room, uint64_t capacity) {
    return room * VIEW_FILES_PERCENT < capacity * VIEW_FILES_NEARLY_FULL_PERCENT;
}

void view_files_put_warning(rows *builder, const view_files_subject *subject) {
    money_invoices_space space;
    if (!money_invoices_space_of(subject->invoices, &space)) return;
    if (!view_files_below_tenth(space.records_free, MONEY_INVOICES_CAP) && !view_files_below_tenth(space.ibans_free, MONEY_INVOICES_IBANS_CAP) &&
        !view_files_below_tenth(space.text_free, MONEY_INVOICES_POOL_BYTES)) {
        return;
    }
    rows_begin(builder, VIEW_FILES_SHAPE_HEAD);
    rows_literal(builder, "Warning: the invoice list is nearly full: room for ");
    view_files_put_count(builder, space.records_free, "more file", "more files");
    rows_literal(builder, ", ");
    view_files_put_count(builder, space.ibans_free, "IBAN", "IBANs");
    rows_literal(builder, " and ");
    view_files_put_count(builder, space.text_free, "byte of text", "bytes of text");
    rows_literal(builder, ".\n");
}

uint32_t view_files_warning_bytes(rows *builder, const view_files_subject *subject) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_files_put_warning(builder, subject);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

void view_files_put_iban_warning(rows *builder) {
    rows_literal(builder, "Warning: the IBAN was not recorded: the list of IBANs is full (");
    view_files_put_number(builder, MONEY_INVOICES_IBANS_CAP);
    rows_literal(builder, ").\n");
}
