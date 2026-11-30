#include "systems/club/invoices/invtool/src/invtool_internal.h"

static bool put_word(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field) {
    core_str_t word = invoices_text(ctx->texts, invoice, field);
    if (invoices_text_waiting(ctx->texts, invoice, field)) {
        invtool_put(text, "(incomplete)");
        return true;
    }
    invtool_put_str(text, word);
    return word.len > 0;
}

static bool put_code(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    core_str_t code = invoices_code(ctx->invoices, invoice, field);
    if ((record->pending & (1u << (field - 1u))) != 0) {
        invtool_put(text, "(incomplete)");
        return true;
    }
    invtool_put_str(text, code);
    return code.len > 0;
}

static bool put_day(core_buf_t *text, int32_t day) {
    if (day != 0) invtool_put_date(text, day);
    return day != 0;
}

static bool put_money(core_buf_t *text, int32_t cents, uint16_t currency, bool with_euro) {
    if (cents != 0) invtool_put_amount(text, cents, currency, with_euro);
    return cents != 0;
}

static bool put_name(core_buf_t *text, core_str_t name) {
    invtool_put_str(text, name);
    return name.len > 0;
}

static bool put_number_value(core_buf_t *text, const invoices_record_t *record, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_ISSUED: return put_day(text, record->issued_day);
    case INVOICES_FIELD_TAX_EVENT: return put_day(text, record->tax_day);
    case INVOICES_FIELD_DUE: return put_day(text, record->due_day);
    case INVOICES_FIELD_NET: return put_money(text, record->net_cents, record->currency, false);
    case INVOICES_FIELD_VAT: return put_money(text, record->vat_cents, record->currency, false);
    case INVOICES_FIELD_GROSS: return put_money(text, record->gross_cents, record->currency, true);
    case INVOICES_FIELD_CURRENCY:
        if (record->currency != 0) invtool_put_currency(text, record->currency);
        return record->currency != 0;
    case INVOICES_FIELD_METHOD: return put_name(text, invoices_method_name(record->method));
    case INVOICES_FIELD_KIND: return put_name(text, invoices_kind_name(record->kind));
    default:
        invtool_put(text, (record->flags & INVOICES_FLAG_PRINTED_PAID) != 0 ? "yes" : "no");
        return true;
    }
}

static bool put_value(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field) {
    switch (field) {
    case INVOICES_FIELD_SUPPLIER:
    case INVOICES_FIELD_VAT_NO:
    case INVOICES_FIELD_NUMBER: return put_word(text, ctx, invoice, field);
    case INVOICES_FIELD_EIK:
    case INVOICES_FIELD_IBAN:
    case INVOICES_FIELD_BIC: return put_code(text, ctx, invoice, field);
    default: return put_number_value(text, invoices_record(ctx->invoices, invoice), field);
    }
}

static void put_field_line(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    uint16_t bit = (uint16_t)(1u << (field - 1u));
    uint8_t sure = record->confidence[field - 1u];
    invtool_put_str(text, invoices_field_name(field));
    invtool_put(text, ": ");
    if (!put_value(text, ctx, invoice, field)) invtool_put(text, "not read");
    if ((record->corrected & bit) == 0 && sure > 0) {
        invtool_put(text, " (confidence ");
        invtool_put_u64(text, sure);
        invtool_put(text, "%)");
    }
    if ((record->review & bit) != 0) {
        invtool_put(text, " NEEDS CHECK");
    } else if ((record->corrected & bit) != 0) {
        invtool_put(text, " (corrected)");
    }
    invtool_end_line(text);
}

void invtool_put_field_lines(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    uint8_t field;
    for (field = 1; field <= INVOICES_FIELDS; field++) put_field_line(text, ctx, invoice, field);
}
