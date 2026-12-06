#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/invoices/view_files/tests/view_files_model.h"

static const char *const mimes[] = {"", "pdf", "image", "sheet", "document", "other"};
static const char *const methods[] = {"", "bank_transfer", "card", "cash", "other"};

static void put_field(fmodel_text *text, const fmodel_world *world, uint32_t invoice, uint8_t field) {
    core_str_t value = fmodel_slot_text(world, invoice, field);
    fmodel_put_or(text, value, fmodel_missing_text(world, invoice, field), "(none)");
}

void fmodel_put_file_line(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    fmodel_put(text, "invoice ");
    fmodel_put_u64(text, invoice);
    fmodel_put(text, " | found ");
    fmodel_put_time(text, record->seen_utc);
    fmodel_put(text, " | ");
    fmodel_put_state(text, world, invoice);
    fmodel_put(text, " | ");
    fmodel_put(text, record->mime >= 1 && record->mime <= 5 ? mimes[record->mime] : "");
    fmodel_put(text, " | ");
    fmodel_put_u64(text, record->size);
    fmodel_put(text, " bytes | md5 ");
    fmodel_put_hex(text, record->checksum, 16);
    fmodel_put(text, " | Drive file ");
    put_field(text, world, invoice, 18);
    fmodel_put(text, " | ");
    put_field(text, world, invoice, 17);
    fmodel_put(text, "\n");
}

static void put_head(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    fmodel_put(text, "invoice ");
    fmodel_put_u64(text, invoice);
    fmodel_put(text, record->issued_day == 0 ? " | found " : " | ");
    fmodel_put_date(text, money_invoices_date(world->invoices, invoice));
    fmodel_put(text, " | ");
    fmodel_put_or(text, fmodel_slot_text(world, invoice, 1), fmodel_missing_text(world, invoice, 1), "(supplier not read)");
    fmodel_put(text, " | EIK ");
    fmodel_put_or(text, money_invoices_code(world->invoices, invoice, 2), false, "none");
    fmodel_put(text, " | no ");
    fmodel_put_or(text, fmodel_slot_text(world, invoice, 6), fmodel_missing_text(world, invoice, 6), "none");
    fmodel_put(text, " | ");
    if (record->gross_cents == 0) {
        fmodel_put(text, "gross not read");
    } else {
        fmodel_put_amount(text, record->gross_cents, record->currency, true);
    }
}

static void put_tail(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    core_str_t iban = money_invoices_code(world->invoices, invoice, 4);
    uint16_t check = money_invoices_check_fields(world->invoices, invoice);
    uint32_t twin = money_invoices_twin(world->invoices, invoice);
    fmodel_put(text, " | ");
    fmodel_put(text, record->method >= 1 && record->method <= 4 ? methods[record->method] : "method not printed");
    fmodel_put(text, " | IBAN ");
    fmodel_put_or(text, iban, false, "none");
    if (iban.len > 0 && !argcode_iban_valid(iban)) fmodel_put(text, " (fails its check)");
    fmodel_put(text, " | ");
    fmodel_put_pay(text, world, invoice);
    if (check != 0) {
        fmodel_put(text, " | check: ");
        fmodel_put_names(text, check);
    }
    if (twin == 0) return;
    fmodel_put(text, " | possible duplicate of invoice ");
    fmodel_put_u64(text, twin);
}

void fmodel_put_invoice_line(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    if (money_invoices_state_of(world->invoices, invoice) != INVOICES_READ) {
        fmodel_put_file_line(text, world, invoice);
        return;
    }
    put_head(text, world, invoice);
    fmodel_put(text, " | ");
    fmodel_put_due(text, world, invoice);
    put_tail(text, world, invoice);
    fmodel_put(text, "\n");
}

static uint32_t missing_fields(const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint32_t missing = 0;
    if (fmodel_slot_text(world, invoice, 1).len == 0) missing |= 1u << 0;
    if (money_invoices_code(world->invoices, invoice, 2).len == 0) missing |= 1u << 1;
    if (fmodel_slot_text(world, invoice, 6).len == 0) missing |= 1u << 5;
    if (record->issued_day == 0) missing |= 1u << 6;
    if (record->gross_cents == 0) missing |= 1u << 11;
    if (record->currency == 0) missing |= 1u << 12;
    if (record->method == INVOICES_METHOD_BANK && money_invoices_code(world->invoices, invoice, 4).len == 0) missing |= 1u << 3;
    return missing;
}

static uint32_t incomplete_fields(const money_invoices_record *record) {
    static const uint8_t fields[8] = {1, 3, 6, 17, 18, 19, 20, 4};
    uint32_t bits = 0;
    for (unsigned slot = 0; slot < 8u; slot++) {
        if ((record->text_missing & (1u << slot)) != 0) bits |= 1u << (fields[slot] - 1u);
    }
    return bits;
}

static void put_list_line(fmodel_text *text, const char *before, uint32_t fields, const char *after) {
    fmodel_put(text, before);
    fmodel_put_names(text, fields);
    fmodel_put(text, after);
}

static void put_totals_check(fmodel_text *text, const money_invoices_record *record) {
    fmodel_put(text, "Check: net ");
    fmodel_put_amount(text, record->net_cents, record->currency, false);
    fmodel_put(text, " + VAT ");
    fmodel_put_amount(text, record->vat_cents, record->currency, false);
    fmodel_put(text, " is ");
    fmodel_put_amount(text, (int64_t)record->net_cents + record->vat_cents, record->currency, false);
    fmodel_put(text, ", not the gross ");
    fmodel_put_amount(text, record->gross_cents, record->currency, false);
    fmodel_put(text, ".\n");
}

void fmodel_put_checks(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint32_t problems = money_invoices_problems(world->invoices, invoice);
    if ((problems & MONEY_INVOICES_PROBLEM_REVIEW) != 0) {
        put_list_line(text, "Check: the reader asks a person to check ", record->review,
                      "; correct_invoice with the right value (also the same value) clears this.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_MISSING) != 0) put_list_line(text, "Check: ", missing_fields(world, invoice), " not read.\n");
    if ((problems & MONEY_INVOICES_PROBLEM_EIK_CHECK) != 0) {
        fmodel_put(text, "Check: the EIK ");
        fmodel_put_str(text, money_invoices_code(world->invoices, invoice, 2));
        fmodel_put(text, " fails its check digit.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_IBAN_CHECK) != 0) {
        fmodel_put(text, "Check: the IBAN ");
        fmodel_put_str(text, money_invoices_code(world->invoices, invoice, 4));
        fmodel_put(text, " fails its check digits; it cannot be paid by bank until corrected.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_TOTALS) != 0) put_totals_check(text, record);
    if ((problems & MONEY_INVOICES_PROBLEM_INCOMPLETE) != 0) {
        put_list_line(text, "Check: ", incomplete_fields(record), " not recorded completely; send the same call again.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_TWIN) != 0) {
        fmodel_put(text, "Check: invoice ");
        fmodel_put_u64(text, money_invoices_twin(world->invoices, invoice));
        fmodel_put(text, " has the same supplier EIK and number; one of them is probably a second scan: mark it with mark_not_an_invoice.\n");
    }
}

static bool below_tenth(uint64_t room, uint64_t capacity) {
    return room * 100u < capacity * 10u;
}

void fmodel_put_warning(fmodel_text *text, const fmodel_world *world) {
    money_invoices_space space;
    if (!money_invoices_space_of(world->invoices, &space)) return;
    if (!below_tenth(space.records_free, 8192) && !below_tenth(space.ibans_free, 1024) && !below_tenth(space.text_free, 524288)) return;
    fmodel_put(text, "Warning: the invoice list is nearly full: room for ");
    fmodel_put_count(text, space.records_free, "more file", "more files");
    fmodel_put(text, ", ");
    fmodel_put_count(text, space.ibans_free, "IBAN", "IBANs");
    fmodel_put(text, " and ");
    fmodel_put_count(text, space.text_free, "byte of text", "bytes of text");
    fmodel_put(text, ".\n");
}
