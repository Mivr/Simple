#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

static const money_invoices_record *read_record(const money_invoices_slice *slice, uint32_t invoice) {
    return money_invoices_state_of(slice, invoice) == INVOICES_READ ? money_invoices_record_of(slice, invoice) : NULL;
}

static bool same_number(const money_invoices_slice *slice, uint32_t invoice, core_str_t number) {
    return core_str_eq(money_invoices_text_of(slice, invoice, INVOICES_FIELD_NUMBER), number);
}

uint32_t money_invoices_twin(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = read_record(slice, invoice);
    core_str_t number = money_invoices_text_of(slice, invoice, INVOICES_FIELD_NUMBER);
    if (record == NULL || record->eik[0] == 0 || number.len == 0) return 0;
    for (uint32_t other = 1; other <= money_invoices_used(slice); other++) {
        if (other == invoice || memcmp(slice->records[other - 1u].eik, record->eik, sizeof record->eik) != 0) continue;
        if (money_invoices_state_of(slice, other) != INVOICES_READ) continue;
        if (same_number(slice, other, number)) return other;
    }
    return 0;
}

static uint16_t missing_if(bool missing, uint8_t field) {
    return missing ? money_invoices_bit(field) : 0;
}

static uint16_t missing_fields(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = &slice->records[invoice - 1u];
    bool no_iban = money_invoices_stored_code(slice, record, INVOICES_FIELD_IBAN).len == 0;
    uint16_t missing = 0;
    missing |= missing_if(money_invoices_text_of(slice, invoice, INVOICES_FIELD_SUPPLIER).len == 0, INVOICES_FIELD_SUPPLIER);
    missing |= missing_if(record->eik[0] == 0, INVOICES_FIELD_EIK);
    missing |= missing_if(money_invoices_text_of(slice, invoice, INVOICES_FIELD_NUMBER).len == 0, INVOICES_FIELD_NUMBER);
    missing |= missing_if(record->issued_day == 0, MONEY_INVOICES_FIELD_ISSUED);
    missing |= missing_if(record->gross_cents == 0, MONEY_INVOICES_FIELD_GROSS);
    missing |= missing_if(record->currency == 0, MONEY_INVOICES_FIELD_CURRENCY);
    missing |= missing_if(record->method == INVOICES_METHOD_BANK && no_iban, INVOICES_FIELD_IBAN);
    return missing;
}

uint16_t money_invoices_check_fields(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = read_record(slice, invoice);
    if (record == NULL) return 0;
    return (uint16_t)(record->review | missing_fields(slice, invoice));
}

static bool totals_differ(const money_invoices_record *record) {
    int64_t difference;
    if (record->net_cents == 0 || record->vat_cents == 0 || record->gross_cents == 0) return false;
    difference = (int64_t)record->net_cents + record->vat_cents - record->gross_cents;
    return difference > MONEY_INVOICES_TOTALS_TOLERANCE_CENTS || difference < -MONEY_INVOICES_TOTALS_TOLERANCE_CENTS;
}

static uint32_t code_problems(const money_invoices_slice *slice, const money_invoices_record *record) {
    core_str_t eik = money_invoices_stored_code(slice, record, INVOICES_FIELD_EIK);
    core_str_t iban = money_invoices_stored_code(slice, record, INVOICES_FIELD_IBAN);
    uint32_t problems = 0;
    if (eik.len != 0 && !argcode_eik_valid(eik)) problems |= MONEY_INVOICES_PROBLEM_EIK_CHECK;
    if (iban.len != 0 && !argcode_iban_valid(iban)) problems |= MONEY_INVOICES_PROBLEM_IBAN_CHECK;
    return problems;
}

static uint32_t read_problems(const money_invoices_slice *slice, uint32_t invoice) {
    const money_invoices_record *record = &slice->records[invoice - 1u];
    uint32_t problems = code_problems(slice, record);
    if (record->review != 0) problems |= MONEY_INVOICES_PROBLEM_REVIEW;
    if (missing_fields(slice, invoice) != 0) problems |= MONEY_INVOICES_PROBLEM_MISSING;
    if (totals_differ(record)) problems |= MONEY_INVOICES_PROBLEM_TOTALS;
    if (record->text_missing != 0) problems |= MONEY_INVOICES_PROBLEM_INCOMPLETE;
    if (money_invoices_twin(slice, invoice) != 0) problems |= MONEY_INVOICES_PROBLEM_TWIN;
    return problems;
}

uint32_t money_invoices_problems(const money_invoices_slice *slice, uint32_t invoice) {
    uint8_t state = money_invoices_state_of(slice, invoice);
    if (state == INVOICES_UNREADABLE) return MONEY_INVOICES_PROBLEM_UNREADABLE;
    return state == INVOICES_READ ? read_problems(slice, invoice) : 0;
}
