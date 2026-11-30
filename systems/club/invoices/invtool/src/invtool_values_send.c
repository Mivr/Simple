#include "systems/club/invoices/invtool/src/invtool_internal.h"

static const uint8_t send_order[] = {INVOICES_FIELD_SUPPLIER, INVOICES_FIELD_NUMBER,      INVOICES_FIELD_VAT_NO,
                                     INVOICES_FIELD_READER_NOTE, INVOICES_FIELD_EIK,   INVOICES_FIELD_BIC,
                                     INVOICES_FIELD_IBAN};
static const uint8_t code_fields[] = {INVOICES_FIELD_EIK, INVOICES_FIELD_IBAN, INVOICES_FIELD_BIC};

static uint16_t bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

void invtool_values_lengths(invtool_values_t *values, invtool_purpose_t purpose) {
    invoices_reading_t *reading = &values->reading;
    size_t position;
    reading->supplier_len = (uint8_t)values->words[INVOICES_FIELD_SUPPLIER - 1u].len;
    reading->number_len = (uint8_t)values->words[INVOICES_FIELD_NUMBER - 1u].len;
    reading->vat_no_len = (uint8_t)values->words[INVOICES_FIELD_VAT_NO - 1u].len;
    reading->codes = 0;
    for (position = 0; position < sizeof code_fields; position++) {
        if (values->words[code_fields[position] - 1u].len > 0) reading->codes |= bit(code_fields[position]);
    }
    if (purpose == INVTOOL_FOR_CORRECTION) reading->fields = values->given;
}

static core_str_t value_of(const invtool_values_t *values, uint8_t field, core_str_t note) {
    return field == INVOICES_FIELD_READER_NOTE ? note : values->words[field - 1u];
}

invtool_sent_t invtool_values_send(invtool_ctx_t *ctx, uint32_t invoice, const invtool_values_t *values,
                                   core_str_t note) {
    invtool_sent_t sent = {INVTOOL_SENT, false};
    size_t position;
    for (position = 0; position < sizeof send_order; position++) {
        core_str_t value = value_of(values, send_order[position], note);
        if (value.len == 0) continue;
        sent.refused = invtool_send_text(ctx, invoice, send_order[position], value, true);
        if (sent.refused == INVTOOL_SENT) continue;
        sent.ibans_full = send_order[position] == INVOICES_FIELD_IBAN && sent.refused == INVOICES_REJECT_IBANS_FULL;
        return sent;
    }
    return sent;
}
