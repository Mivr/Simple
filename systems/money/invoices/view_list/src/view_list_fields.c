#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

static bool view_list_put_word(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    core_str_t word = invoices_lines_text(&subject->world, invoice, field);
    if (invoices_lines_text_missing(&subject->world, invoice, field)) {
        rows_literal(builder, "(incomplete)");
        return true;
    }
    invoices_lines_put_user(builder, word);
    return word.len > 0;
}

static bool view_list_put_stored_code(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    core_str_t code = money_invoices_code(subject->world.invoices, invoice, field);
    if (field == INVOICES_FIELD_IBAN && invoices_lines_text_missing(&subject->world, invoice, field)) {
        rows_literal(builder, "(incomplete)");
        return true;
    }
    invoices_lines_put_user(builder, code);
    return code.len > 0;
}

static bool view_list_put_day(rows *builder, int32_t day) {
    if (day != 0) invoices_lines_put_date(builder, day);
    return day != 0;
}

static bool view_list_put_money(rows *builder, int32_t cents, uint16_t currency, bool with_euro) {
    if (cents != 0) invoices_lines_put_amount(builder, cents, currency, with_euro);
    return cents != 0;
}

static bool view_list_put_name(rows *builder, core_str_t name) {
    rows_text(builder, INVOICES_LINES_KEY_TEXT, name);
    return name.len > 0;
}

static bool view_list_put_day_value(rows *builder, const money_invoices_record *record, uint8_t field) {
    int32_t day = record->issued_day;
    if (field == MONEY_INVOICES_FIELD_TAX_EVENT) day = record->tax_day;
    if (field == MONEY_INVOICES_FIELD_DUE) day = record->due_day;
    return view_list_put_day(builder, day);
}

static bool view_list_put_money_value(rows *builder, const money_invoices_record *record, uint8_t field) {
    if (field == MONEY_INVOICES_FIELD_NET) return view_list_put_money(builder, record->net_cents, record->currency, false);
    if (field == MONEY_INVOICES_FIELD_VAT) return view_list_put_money(builder, record->vat_cents, record->currency, false);
    return view_list_put_money(builder, record->gross_cents, record->currency, true);
}

static bool view_list_put_number_value(rows *builder, const money_invoices_record *record, uint8_t field) {
    if (field >= MONEY_INVOICES_FIELD_ISSUED && field <= MONEY_INVOICES_FIELD_DUE) {
        return view_list_put_day_value(builder, record, field);
    }
    if (field >= MONEY_INVOICES_FIELD_NET && field <= MONEY_INVOICES_FIELD_GROSS) {
        return view_list_put_money_value(builder, record, field);
    }
    switch (field) {
    case MONEY_INVOICES_FIELD_CURRENCY:
        if (record->currency != 0) invoices_lines_put_currency(builder, record->currency);
        return record->currency != 0;
    case MONEY_INVOICES_FIELD_METHOD: return view_list_put_name(builder, invoices_lines_method_name(record->method));
    case MONEY_INVOICES_FIELD_KIND: return view_list_put_name(builder, invoices_lines_kind_name(record->kind));
    default:
        rows_literal(builder, (record->flags & INVOICES_FLAG_PRINTED_PAID) != 0 ? "yes" : "no");
        return true;
    }
}

static bool view_list_put_value(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER:
    case INVOICES_FIELD_VAT_NO:
    case INVOICES_FIELD_NUMBER: return view_list_put_word(builder, subject, invoice, field);
    case INVOICES_FIELD_EIK:
    case INVOICES_FIELD_IBAN:
    case INVOICES_FIELD_BIC: return view_list_put_stored_code(builder, subject, invoice, field);
    default: return view_list_put_number_value(builder, money_invoices_record_of(subject->world.invoices, invoice), field);
    }
}

static void view_list_put_field_line(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    uint16_t bit = (uint16_t)(1u << (field - 1u));
    uint8_t sure = record->confidence[field - 1u];
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    rows_text(builder, INVOICES_LINES_KEY_TEXT, invoices_lines_field_name(field));
    rows_literal(builder, ": ");
    if (!view_list_put_value(builder, subject, invoice, field)) rows_literal(builder, "not read");
    if ((record->corrected & bit) == 0 && sure > 0) {
        rows_literal(builder, " (confidence ");
        invoices_lines_put_number(builder, sure);
        rows_literal(builder, "%)");
    }
    if ((record->review & bit) != 0) {
        rows_literal(builder, " NEEDS CHECK");
    } else if ((record->corrected & bit) != 0) {
        rows_literal(builder, " (corrected)");
    }
    rows_literal(builder, "\n");
}

void view_list_put_field_lines(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    for (uint8_t field = 1; field <= INVOICES_FIELDS; field++) view_list_put_field_line(builder, subject, invoice, field);
}
