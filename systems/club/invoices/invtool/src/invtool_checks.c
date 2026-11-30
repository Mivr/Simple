#include "systems/club/invoices/invtool/src/invtool_internal.h"

enum { PERCENT = 100 };

static const uint8_t text_fields[] = {INVOICES_FIELD_SUPPLIER,  INVOICES_FIELD_VAT_NO,      INVOICES_FIELD_NUMBER,
                                      INVOICES_FIELD_PATH,      INVOICES_FIELD_DRIVE_ID,    INVOICES_FIELD_READER_NOTE,
                                      INVOICES_FIELD_PERSON_NOTE};
static const invtool_noun_t file_noun = {"more file", "more files"};
static const invtool_noun_t iban_noun = {"IBAN", "IBANs"};
static const invtool_noun_t byte_noun = {"byte of text", "bytes of text"};

static uint32_t bit(uint8_t field) {
    return 1u << (field - 1u);
}

static uint32_t missing_if(bool missing, uint8_t field) {
    return missing ? bit(field) : 0u;
}

static uint32_t missing_fields(const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    bool no_iban = invoices_code(ctx->invoices, invoice, INVOICES_FIELD_IBAN).len == 0;
    uint32_t missing = 0;
    core_str_t supplier = invoices_text(ctx->texts, invoice, INVOICES_FIELD_SUPPLIER);
    missing |= missing_if(supplier.len == 0, INVOICES_FIELD_SUPPLIER);
    missing |= missing_if(invoices_code(ctx->invoices, invoice, INVOICES_FIELD_EIK).len == 0, INVOICES_FIELD_EIK);
    missing |= missing_if(invoices_text(ctx->texts, invoice, INVOICES_FIELD_NUMBER).len == 0, INVOICES_FIELD_NUMBER);
    missing |= missing_if(record->issued_day == 0, INVOICES_FIELD_ISSUED);
    missing |= missing_if(record->gross_cents == 0, INVOICES_FIELD_GROSS);
    missing |= missing_if(record->currency == 0, INVOICES_FIELD_CURRENCY);
    missing |= missing_if(record->method == INVOICES_METHOD_BANK && no_iban, INVOICES_FIELD_IBAN);
    return missing;
}

static uint32_t incomplete_fields(const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    uint32_t incomplete = record->pending;
    size_t position;
    for (position = 0; position < sizeof text_fields; position++) {
        if (invoices_text_waiting(ctx->texts, invoice, text_fields[position])) incomplete |= bit(text_fields[position]);
    }
    return incomplete;
}

static void put_fields_line(core_buf_t *text, const char *before, uint32_t fields, const char *after) {
    invtool_put(text, before);
    invtool_put_field_names(text, fields);
    invtool_put_line(text, after);
}

static void put_code_line(core_buf_t *text, const char *before, core_str_t code, const char *after) {
    invtool_put(text, before);
    invtool_put_str(text, code);
    invtool_put_line(text, after);
}

static void put_totals_line(core_buf_t *text, const invoices_record_t *record) {
    invtool_put(text, "Check: net ");
    invtool_put_amount(text, record->net_cents, record->currency, false);
    invtool_put(text, " + VAT ");
    invtool_put_amount(text, record->vat_cents, record->currency, false);
    invtool_put(text, " is ");
    invtool_put_amount(text, (int64_t)record->net_cents + record->vat_cents, record->currency, false);
    invtool_put(text, ", not the gross ");
    invtool_put_amount(text, record->gross_cents, record->currency, false);
    invtool_put_line(text, ".");
}

static void put_twin_line(core_buf_t *text, uint32_t twin) {
    invtool_put(text, "Check: invoice ");
    invtool_put_u64(text, twin);
    invtool_put_line(text, " has the same supplier EIK and number; one of them is probably a second scan: mark it "
                           "with mark_not_an_invoice.");
}

static void put_code_checks(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint32_t problems) {
    if ((problems & INVOICES_PROBLEM_EIK_CHECK) != 0) {
        put_code_line(text, "Check: the EIK ", invoices_code(ctx->invoices, invoice, INVOICES_FIELD_EIK),
                      " fails its check digit.");
    }
    if ((problems & INVOICES_PROBLEM_IBAN_CHECK) != 0) {
        put_code_line(text, "Check: the IBAN ", invoices_code(ctx->invoices, invoice, INVOICES_FIELD_IBAN),
                      " fails its check digits; it cannot be paid by bank until corrected.");
    }
}

void invtool_put_checks(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    uint32_t problems = invoices_problems(ctx->invoices, ctx->texts, invoice);
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    if (record == NULL) return;
    if ((problems & INVOICES_PROBLEM_REVIEW) != 0) {
        put_fields_line(text, "Check: the reader asks a person to check ", record->review,
                        "; correct_invoice with the right value (also the same value) clears this.");
    }
    if ((problems & INVOICES_PROBLEM_MISSING) != 0) {
        put_fields_line(text, "Check: ", missing_fields(ctx, invoice), " not read.");
    }
    put_code_checks(text, ctx, invoice, problems);
    if ((problems & INVOICES_PROBLEM_TOTALS) != 0) put_totals_line(text, record);
    if ((problems & INVOICES_PROBLEM_INCOMPLETE) != 0) {
        put_fields_line(text, "Check: ", incomplete_fields(ctx, invoice),
                        " not recorded completely; send the same call again.");
    }
    if ((problems & INVOICES_PROBLEM_TWIN) != 0) put_twin_line(text, invoices_twin(ctx->invoices, ctx->texts, invoice));
}

static bool below_tenth(uint64_t room, uint64_t capacity) {
    return room * PERCENT < capacity * INVTOOL_NEARLY_FULL_PERCENT;
}

void invtool_put_warning(core_buf_t *text, const invtool_ctx_t *ctx) {
    invoices_space_t space;
    if (!invoices_space(ctx->invoices, ctx->texts, &space)) return;
    if (!below_tenth(space.records_free, INVOICES_CAP) && !below_tenth(space.ibans_free, INVOICES_IBANS_CAP) &&
        !below_tenth(space.text_free, INVOICES_TEXT_POOL)) {
        return;
    }
    invtool_put(text, "Warning: the invoice list is nearly full: room for ");
    invtool_put_count(text, space.records_free, file_noun);
    invtool_put(text, ", ");
    invtool_put_count(text, space.ibans_free, iban_noun);
    invtool_put(text, " and ");
    invtool_put_count(text, space.text_free, byte_noun);
    invtool_put_line(text, ".");
}

size_t invtool_warning_bytes(core_buf_t *text, const invtool_ctx_t *ctx) {
    size_t mark = core_buf_len(text);
    invtool_put_warning(text, ctx);
    return invtool_measure_end(text, mark);
}

void invtool_put_iban_warning(core_buf_t *text) {
    invtool_put(text, "Warning: the IBAN was not recorded: the list of IBANs is full (");
    invtool_put_u64(text, INVOICES_IBANS_CAP);
    invtool_put_line(text, ").");
}
