#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    uint32_t invoice;
    bool by_md5;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
} get_query_t;

static const char *const get_names[] = {"invoice_id", "md5"};

static bool get_args(const invtool_ctx_t *bound, const json_value_t *args, get_query_t *query, core_buf_t *text) {
    const json_value_t *md5 = invtool_arg(args, "md5");
    invtool_arg_t invoice;
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, get_names, sizeof get_names / sizeof get_names[0], text)) return false;
    invoice = invtool_arg_invoice(bound, args, &query->invoice, text);
    if (invoice == INVTOOL_ARG_BAD) return false;
    if (md5 != NULL && !invtool_md5_of(md5, query->checksum)) {
        return invtool_fail(text, "md5: give the file's MD5 checksum as 32 hexadecimal digits.");
    }
    if ((invoice == INVTOOL_ARG_GIVEN) == (md5 != NULL)) return invtool_fail(text, "give either invoice_id or md5.");
    query->by_md5 = md5 != NULL;
    return true;
}

static void put_heading(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    invtool_put(text, "Invoice ");
    invtool_put_u64(text, invoice);
    invtool_put(text, ": ");
    invtool_put_state(text, ctx, invoice);
    if (invoices_state(ctx->invoices, invoice) == INVOICES_READ) {
        invtool_put(text, "; ");
        invtool_put_pay(text, ctx, invoice);
        invtool_put(text, ", ");
        invtool_put_due(text, ctx, invoice);
    }
    invtool_put_line(text, ".");
}

static void put_drive(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    core_str_t drive_id = invoices_text(ctx->texts, invoice, INVOICES_FIELD_DRIVE_ID);
    invtool_put(text, " | Drive file ");
    if (drive_id.len == 0) {
        invtool_put(text, "(incomplete)");
        return;
    }
    invtool_put_str(text, drive_id);
    invtool_put(text, " (https://drive.google.com/file/d/");
    invtool_put_str(text, drive_id);
    invtool_put(text, "/view)");
}

static void put_file(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    invtool_put(text, "File: ");
    invtool_put_or(text, invoices_text(ctx->texts, invoice, INVOICES_FIELD_PATH),
                   invoices_text_waiting(ctx->texts, invoice, INVOICES_FIELD_PATH), "(incomplete)");
    put_drive(text, ctx, invoice);
    invtool_put(text, " | ");
    invtool_put_str(text, invoices_mime_name(record->mime));
    invtool_put(text, " | ");
    invtool_put_u64(text, record->size);
    invtool_put(text, " bytes | md5 ");
    invtool_put_hex(text, record->checksum, INVOICES_CHECKSUM_BYTES);
    invtool_put(text, " | modified ");
    if (record->modified_utc > 0) {
        invtool_put_time(text, record->modified_utc);
    } else {
        invtool_put(text, "unknown");
    }
    invtool_put(text, " | found ");
    invtool_put_time(text, record->seen_utc);
    invtool_end_line(text);
}

static void put_reading(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    invtool_put_field_lines(text, ctx, invoice);
    if (record->reader_state == INVOICES_READ) {
        invtool_put_line(text, (record->flags & INVOICES_FLAG_CLAUDE) != 0 ? "Read by local models and Claude."
                                                                            : "Read by local models.");
    }
    if (record->corrected == 0) return;
    invtool_put(text, "Corrected by ");
    invtool_put_person(text, ctx, record->decided_by);
    core_buf_put_char(text, ' ');
    invtool_put_time(text, record->decided_utc);
    invtool_put_line(text, ".");
}

static void put_link(core_buf_t *text, invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) invtool_put_cash_entry(text, ctx, record->paid_ref, true);
    if (record->paid_by != INVOICES_PAID_BY_REQUEST) return;
    invtool_put(text, "Payment request ");
    invtool_put_u64(text, record->paid_ref);
    invtool_put(text, ": ");
    invtool_put_request_word(text, invtool_request_status(ctx, record->paid_ref));
    invtool_put_line(text, ".");
}

static void put_note(core_buf_t *text, const invtool_ctx_t *ctx, uint32_t invoice, uint8_t field, const char *label) {
    core_str_t note = invoices_text(ctx->texts, invoice, field);
    bool waiting = invoices_text_waiting(ctx->texts, invoice, field);
    if (note.len == 0 && !waiting) return;
    invtool_put(text, label);
    invtool_put_or(text, note, waiting, "");
    invtool_end_line(text);
}

static void show(core_buf_t *text, invtool_ctx_t *ctx, uint32_t invoice) {
    const invoices_record_t *record = invoices_record(ctx->invoices, invoice);
    bool read = invoices_state(ctx->invoices, invoice) == INVOICES_READ;
    put_heading(text, ctx, invoice);
    put_file(text, ctx, invoice);
    if (read) put_reading(text, ctx, invoice);
    put_link(text, ctx, invoice);
    if (read && record->method == INVOICES_METHOD_CASH &&
        invoices_pay_state(ctx->invoices, ctx->ledger, &ctx->requests, invoice) == INVOICES_PAY_UNPAID) {
        invtool_put_cash_candidates(text, ctx, invoice);
    }
    invtool_put_checks(text, ctx, invoice);
    put_note(text, ctx, invoice, INVOICES_FIELD_READER_NOTE, "Reader note: ");
    if (record->verdict == INVOICES_VERDICT_NOT_INVOICE || record->paid_by == INVOICES_PAID_ELSEWHERE) {
        put_note(text, ctx, invoice, INVOICES_FIELD_PERSON_NOTE, "Note: ");
    }
}

bool invtool_get_invoice(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    get_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!get_args(bound, args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    if (query.by_md5) query.invoice = invoices_by_checksum(bound->invoices, query.checksum);
    if (query.invoice == 0) {
        invtool_put(text, "No invoice has md5 ");
        invtool_put_hex(text, query.checksum, INVOICES_CHECKSUM_BYTES);
        invtool_put_line(text, ".");
        return invtool_finish(text, is_error, true);
    }
    show(text, bound, query.invoice);
    return invtool_finish(text, is_error, true);
}
