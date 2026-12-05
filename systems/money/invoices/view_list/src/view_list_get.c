#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

static void view_list_put_heading(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    rows_begin(builder, VIEW_LIST_SHAPE_HEAD);
    rows_literal(builder, "Invoice ");
    view_list_put_id(builder, invoice);
    rows_literal(builder, ": ");
    view_list_put_state(builder, subject, invoice);
    if (money_invoices_state_of(subject->invoices, invoice) == INVOICES_READ) {
        rows_literal(builder, "; ");
        view_list_put_pay(builder, subject, invoice);
        rows_literal(builder, ", ");
        view_list_put_due(builder, subject, invoice);
    }
    rows_literal(builder, ".\n");
}

static void view_list_put_drive(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    core_str_t drive_id = view_list_text(subject, invoice, INVOICES_FIELD_DRIVE_ID);
    rows_literal(builder, " | Drive file ");
    if (drive_id.len == 0) {
        rows_literal(builder, "(incomplete)");
        return;
    }
    view_list_put_user(builder, drive_id);
    rows_literal(builder, " (https://drive.google.com/file/d/");
    view_list_put_user(builder, drive_id);
    rows_literal(builder, "/view)");
}

static void view_list_put_modified(rows *builder, const money_invoices_record *record) {
    rows_literal(builder, " | modified ");
    if (record->modified_utc > 0) {
        view_list_put_time(builder, record->modified_utc);
    } else {
        rows_literal(builder, "unknown");
    }
    rows_literal(builder, " | found ");
    view_list_put_time(builder, record->seen_utc);
    rows_literal(builder, "\n");
}

static void view_list_put_file(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    core_str_t path = view_list_text(subject, invoice, INVOICES_FIELD_PATH);
    rows_begin(builder, VIEW_LIST_SHAPE_LINE);
    rows_literal(builder, "File: ");
    view_list_put_or(builder, path, view_list_text_missing(subject, invoice, INVOICES_FIELD_PATH), "(incomplete)");
    view_list_put_drive(builder, subject, invoice);
    rows_literal(builder, " | ");
    rows_text(builder, VIEW_LIST_KEY_TEXT, view_list_mime_name(record->mime));
    rows_literal(builder, " | ");
    rows_unsigned(builder, VIEW_LIST_KEY_SIZE, record->size);
    rows_literal(builder, " bytes | md5 ");
    view_list_put_hex(builder, record->checksum, INVOICES_CHECKSUM_BYTES);
    view_list_put_modified(builder, record);
}

static void view_list_put_reading(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    view_list_put_field_lines(builder, subject, invoice);
    if (record->reader_state == INVOICES_READ) {
        rows_begin(builder, VIEW_LIST_SHAPE_LINE);
        rows_literal(builder, (record->flags & INVOICES_FLAG_CLAUDE) != 0 ? "Read by local models and Claude.\n"
                                                                          : "Read by local models.\n");
    }
    if (record->corrected == 0) return;
    rows_begin(builder, VIEW_LIST_SHAPE_LINE);
    rows_literal(builder, "Corrected by ");
    view_list_put_person(builder, subject, record->decided_by);
    rows_literal(builder, " ");
    view_list_put_time(builder, record->decided_utc);
    rows_literal(builder, ".\n");
}

static void view_list_put_link(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) view_list_put_cash_entry(builder, subject, record->paid_ref, true);
    if (record->paid_by != INVOICES_PAID_BY_REQUEST) return;
    rows_begin(builder, VIEW_LIST_SHAPE_LINE);
    rows_literal(builder, "Payment request ");
    view_list_put_id(builder, record->paid_ref);
    rows_literal(builder, ": ");
    view_list_put_request_word(builder, view_list_request_status(subject, record->paid_ref));
    rows_literal(builder, ".\n");
}

static void view_list_put_labelled(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    core_str_t note = view_list_text(subject, invoice, field);
    bool missing = view_list_text_missing(subject, invoice, field);
    if (note.len == 0 && !missing) return;
    rows_begin(builder, VIEW_LIST_SHAPE_LINE);
    rows_literal(builder, field == INVOICES_FIELD_READER_NOTE ? "Reader note: " : "Note: ");
    view_list_put_or(builder, note, missing, "");
    rows_literal(builder, "\n");
}

static void view_list_show(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    bool read = money_invoices_state_of(subject->invoices, invoice) == INVOICES_READ;
    view_list_put_heading(builder, subject, invoice);
    view_list_put_file(builder, subject, invoice);
    if (read) view_list_put_reading(builder, subject, invoice);
    view_list_put_link(builder, subject, invoice);
    if (read && record->method == INVOICES_METHOD_CASH && view_list_pay_state(subject, invoice) == INVOICES_PAY_UNPAID) {
        view_list_put_cash_candidates(builder, subject, invoice);
    }
    view_list_put_checks(builder, subject, invoice);
    view_list_put_labelled(builder, subject, invoice, INVOICES_FIELD_READER_NOTE);
    if (record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE || record->paid_by == INVOICES_PAID_ELSEWHERE) {
        view_list_put_labelled(builder, subject, invoice, INVOICES_FIELD_PERSON_NOTE);
    }
}

void view_list_fill_get(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    const invoices_answered_list *answered = view_subject->answered;
    if (answered->invoice == 0u) {
        rows_begin(builder, VIEW_LIST_SHAPE_HEAD);
        rows_literal(builder, "No invoice has md5 ");
        view_list_put_hex(builder, answered->checksum, INVOICES_CHECKSUM_BYTES);
        rows_literal(builder, ".\n");
        return;
    }
    view_list_show(builder, view_subject, answered->invoice);
}
