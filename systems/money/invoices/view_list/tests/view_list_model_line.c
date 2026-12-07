#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/invoices/view_list/tests/view_list_model.h"

static const char *const mimes[] = {"", "pdf", "image", "sheet", "document", "other"};
static const char *const methods[] = {"", "bank_transfer", "card", "cash", "other"};

static void put_field(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    core_str_t value = model_slot_text(world, invoice, field);
    model_put_or(text, value, model_missing_text(world, invoice, field), "(none)");
}

void model_put_file_line(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    view_list_model_put(text, "invoice ");
    model_put_u64(text, invoice);
    view_list_model_put(text, " | found ");
    model_put_time(text, record->seen_utc);
    view_list_model_put(text, " | ");
    model_put_state(text, world, invoice);
    view_list_model_put(text, " | ");
    view_list_model_put(text, record->mime >= 1 && record->mime <= 5 ? mimes[record->mime] : "");
    view_list_model_put(text, " | ");
    model_put_u64(text, record->size);
    view_list_model_put(text, " bytes | md5 ");
    model_put_hex(text, record->checksum, 16);
    view_list_model_put(text, " | Drive file ");
    put_field(text, world, invoice, 18);
    view_list_model_put(text, " | ");
    put_field(text, world, invoice, 17);
    view_list_model_put(text, "\n");
}

static void put_head(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    view_list_model_put(text, "invoice ");
    model_put_u64(text, invoice);
    view_list_model_put(text, record->issued_day == 0 ? " | found " : " | ");
    model_put_date(text, money_invoices_date(world->invoices, invoice));
    view_list_model_put(text, " | ");
    model_put_or(text, model_slot_text(world, invoice, 1), model_missing_text(world, invoice, 1), "(supplier not read)");
    view_list_model_put(text, " | EIK ");
    model_put_or(text, money_invoices_code(world->invoices, invoice, 2), false, "none");
    view_list_model_put(text, " | no ");
    model_put_or(text, model_slot_text(world, invoice, 6), model_missing_text(world, invoice, 6), "none");
    view_list_model_put(text, " | ");
    if (record->gross_cents == 0) {
        view_list_model_put(text, "gross not read");
    } else {
        model_put_amount(text, record->gross_cents, record->currency, true);
    }
}

static void put_tail(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    core_str_t iban = money_invoices_code(world->invoices, invoice, 4);
    uint16_t check = money_invoices_check_fields(world->invoices, invoice);
    uint32_t twin = money_invoices_twin(world->invoices, invoice);
    view_list_model_put(text, " | ");
    view_list_model_put(text, record->method >= 1 && record->method <= 4 ? methods[record->method] : "method not printed");
    view_list_model_put(text, " | IBAN ");
    model_put_or(text, iban, false, "none");
    if (iban.len > 0 && !argcode_iban_valid(iban)) view_list_model_put(text, " (fails its check)");
    view_list_model_put(text, " | ");
    model_put_pay(text, world, invoice);
    if (check != 0) {
        view_list_model_put(text, " | check: ");
        model_put_names(text, check);
    }
    if (twin == 0) return;
    view_list_model_put(text, " | possible duplicate of invoice ");
    model_put_u64(text, twin);
}

void model_put_invoice_line(model_text *text, const model_world *world, uint32_t invoice) {
    if (money_invoices_state_of(world->invoices, invoice) != INVOICES_READ) {
        model_put_file_line(text, world, invoice);
        return;
    }
    put_head(text, world, invoice);
    view_list_model_put(text, " | ");
    model_put_due(text, world, invoice);
    put_tail(text, world, invoice);
    view_list_model_put(text, "\n");
}

static uint32_t missing_fields(const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint32_t missing = 0;
    if (model_slot_text(world, invoice, 1).len == 0) missing |= 1u << 0;
    if (money_invoices_code(world->invoices, invoice, 2).len == 0) missing |= 1u << 1;
    if (model_slot_text(world, invoice, 6).len == 0) missing |= 1u << 5;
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

static void put_list_line(model_text *text, const char *before, uint32_t fields, const char *after) {
    view_list_model_put(text, before);
    model_put_names(text, fields);
    view_list_model_put(text, after);
}

static void put_totals_check(model_text *text, const money_invoices_record *record) {
    view_list_model_put(text, "Check: net ");
    model_put_amount(text, record->net_cents, record->currency, false);
    view_list_model_put(text, " + VAT ");
    model_put_amount(text, record->vat_cents, record->currency, false);
    view_list_model_put(text, " is ");
    model_put_amount(text, (int64_t)record->net_cents + record->vat_cents, record->currency, false);
    view_list_model_put(text, ", not the gross ");
    model_put_amount(text, record->gross_cents, record->currency, false);
    view_list_model_put(text, ".\n");
}

void model_put_checks(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint32_t problems = money_invoices_problems(world->invoices, invoice);
    if ((problems & MONEY_INVOICES_PROBLEM_REVIEW) != 0) {
        put_list_line(text, "Check: the reader asks a person to check ", record->review,
                      "; correct_invoice with the right value (also the same value) clears this.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_MISSING) != 0) put_list_line(text, "Check: ", missing_fields(world, invoice), " not read.\n");
    if ((problems & MONEY_INVOICES_PROBLEM_EIK_CHECK) != 0) {
        view_list_model_put(text, "Check: the EIK ");
        view_list_model_put_str(text, money_invoices_code(world->invoices, invoice, 2));
        view_list_model_put(text, " fails its check digit.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_IBAN_CHECK) != 0) {
        view_list_model_put(text, "Check: the IBAN ");
        view_list_model_put_str(text, money_invoices_code(world->invoices, invoice, 4));
        view_list_model_put(text, " fails its check digits; it cannot be paid by bank until corrected.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_TOTALS) != 0) put_totals_check(text, record);
    if ((problems & MONEY_INVOICES_PROBLEM_INCOMPLETE) != 0) {
        put_list_line(text, "Check: ", incomplete_fields(record), " not recorded completely; send the same call again.\n");
    }
    if ((problems & MONEY_INVOICES_PROBLEM_TWIN) != 0) {
        view_list_model_put(text, "Check: invoice ");
        model_put_u64(text, money_invoices_twin(world->invoices, invoice));
        view_list_model_put(text, " has the same supplier EIK and number; one of them is probably a second scan: mark it with mark_not_an_invoice.\n");
    }
}

static bool below_tenth(uint64_t room, uint64_t capacity) {
    return room * 100u < capacity * 10u;
}

void model_put_warning(model_text *text, const model_world *world) {
    money_invoices_space space;
    if (!money_invoices_space_of(world->invoices, &space)) return;
    if (!below_tenth(space.records_free, 8192) && !below_tenth(space.ibans_free, 1024) && !below_tenth(space.text_free, 524288)) return;
    view_list_model_put(text, "Warning: the invoice list is nearly full: room for ");
    model_put_count(text, space.records_free, "more file", "more files");
    view_list_model_put(text, ", ");
    model_put_count(text, space.ibans_free, "IBAN", "IBANs");
    view_list_model_put(text, " and ");
    model_put_count(text, space.text_free, "byte of text", "bytes of text");
    view_list_model_put(text, ".\n");
}
