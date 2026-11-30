#include "systems/club/invoices/invtool/src/invtool_internal.h"

static void put_text_field(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field,
                           const char *fallback) {
    invtool_put_or(text, invoices_text(ctx->texts, invoice, field), invoices_text_waiting(ctx->texts, invoice, field),
                   fallback);
}

void invtool_put_file_line(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    if (record == NULL) return;
    invtool_put(text, "invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, " | found ");
    invtool_put_time(text, record->seen_utc);
    invtool_put(text, " | ");
    invtool_put_state(text, ctx, invoice);
    invtool_put(text, " | ");
    invtool_put_str(text, invoices_mime_name(record->mime));
    invtool_put(text, " | ");
    invtool_put_u64(text, record->size);
    invtool_put(text, " bytes | md5 ");
    invtool_put_hex(text, record->checksum, INVOICES_CHECKSUM_BYTES);
    invtool_put(text, " | Drive file ");
    put_text_field(text, ctx, invoice, INVOICES_FIELD_DRIVE_ID, "(none)");
    invtool_put(text, " | ");
    put_text_field(text, ctx, invoice, INVOICES_FIELD_PATH, "(none)");
    invtool_end_line(text);
}

static void put_code(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field) {
    invtool_put_or(text, invoices_code(ctx->invoices, invoice, field), false, "none");
}

static void put_gross(core_buf_t *text, const invoices_record_t *record) {
    if (record->gross_cents == 0) {
        invtool_put(text, "gross not read");
        return;
    }
    invtool_put_amount(text, record->gross_cents, record->currency, true);
}

static void put_head(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    invtool_put(text, "invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, " | ");
    if (record->issued_day == 0) invtool_put(text, "found ");
    invtool_put_date(text, invoices_date(ctx->invoices, invoice));
    invtool_put(text, " | ");
    put_text_field(text, ctx, invoice, INVOICES_FIELD_SUPPLIER, "(supplier not read)");
    invtool_put(text, " | EIK ");
    put_code(text, ctx, invoice, INVOICES_FIELD_EIK);
    invtool_put(text, " | no ");
    put_text_field(text, ctx, invoice, INVOICES_FIELD_NUMBER, "none");
    invtool_put(text, " | ");
    put_gross(text, record);
}

static void put_tail(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    core_str_t iban = invoices_code(ctx->invoices, invoice, INVOICES_FIELD_IBAN);
    uint16_t check = invoices_check_fields(ctx->invoices, ctx->texts, invoice);
    uint32_t twin = invoices_twin(ctx->invoices, ctx->texts, invoice);
    invtool_put(text, " | ");
    invtool_put_or(text, invoices_method_name(record->method), false, "method not printed");
    invtool_put(text, " | IBAN ");
    put_code(text, ctx, invoice, INVOICES_FIELD_IBAN);
    if (iban.len > 0 && !invoices_iban_valid(iban)) invtool_put(text, " (fails its check)");
    invtool_put(text, " | ");
    invtool_put_pay(text, ctx, invoice);
    if (check != 0) {
        invtool_put(text, " | check: ");
        invtool_put_field_names(text, check);
    }
    if (twin == 0) return;
    invtool_put(text, " | possible duplicate of invoice ");
    invtool_put_u64(text, twin);
}

void invtool_put_invoice_line(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    if (invoices_state(ctx->invoices, invoice) != INVOICES_READ) {
        invtool_put_file_line(text, ctx, invoice);
        return;
    }
    put_head(text, ctx, invoice);
    invtool_put(text, " | ");
    invtool_put_due(text, ctx, invoice);
    put_tail(text, ctx, invoice);
    invtool_end_line(text);
}

void invtool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset, invtool_noun_t noun) {
    core_buf_put_u64(text, not_shown);
    invtool_put(text, " more ");
    invtool_put(text, not_shown == 1u ? noun.one : noun.many);
    invtool_put(text, " not shown; call again with offset ");
    invtool_put_u64(text, next_offset);
    invtool_put_line(text, " to see them.");
}

size_t invtool_put_page(core_buf_t *text, const invtool_ctx_t *ctx, const uint32_t *ids, size_t count, size_t limit) {
    size_t shown;
    for (shown = 0; shown < count; shown++) {
        size_t mark = core_buf_len(text);
        invtool_put_invoice_line(text, ctx, ids[shown]);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            break;
        }
    }
    return shown;
}
