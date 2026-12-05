#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

static void view_files_put_incomplete(rows *builder) {
    rows_begin(builder, VIEW_FILES_SHAPE_HEAD);
    rows_literal(builder, "Warning: the path or Drive file id was not recorded completely; submit the file again to complete it.\n");
}

static bool view_files_incomplete(const view_files_subject *subject, uint32_t invoice) {
    return view_files_text_missing(subject, invoice, INVOICES_FIELD_PATH) || view_files_text_missing(subject, invoice, INVOICES_FIELD_DRIVE_ID);
}

static void view_files_put_added(rows *builder, const view_files_subject *subject) {
    uint32_t invoice = subject->answered->invoice;
    rows_begin(builder, VIEW_FILES_SHAPE_HEAD);
    rows_literal(builder, "Added invoice ");
    view_files_put_id(builder, invoice);
    rows_literal(builder, ": waiting to be read.\n");
    view_files_put_file_line(builder, subject, invoice);
    if (view_files_incomplete(subject, invoice)) view_files_put_incomplete(builder);
    view_files_put_warning(builder, subject);
}

static void view_files_put_copy(rows *builder, const view_files_subject *subject) {
    rows_begin(builder, VIEW_FILES_SHAPE_HEAD);
    rows_literal(builder, "This copy (Drive file ");
    view_files_put_user(builder, subject->drive_id);
    rows_literal(builder, ", ");
    view_files_put_user(builder, subject->path);
    rows_literal(builder, ") is not recorded.\n");
}

static bool view_files_same_copy(const view_files_subject *subject, uint32_t invoice) {
    core_str_t stored = view_files_text(subject, invoice, INVOICES_FIELD_DRIVE_ID);
    return core_str_eq(stored, subject->drive_id);
}

static void view_files_put_known(rows *builder, const view_files_subject *subject) {
    const invoices_answered_files *answered = subject->answered;
    rows_begin(builder, VIEW_FILES_SHAPE_HEAD);
    rows_literal(builder, "Already known: invoice ");
    view_files_put_id(builder, answered->invoice);
    rows_literal(builder, " has the same content; nothing added.\n");
    view_files_put_file_line(builder, subject, answered->invoice);
    if (!view_files_same_copy(subject, answered->invoice)) view_files_put_copy(builder, subject);
    if ((answered->flags & INVOICES_FILES_TEXT_INCOMPLETE) != 0u) view_files_put_incomplete(builder);
    if ((answered->flags & INVOICES_FILES_TOPPED_UP) != 0u) view_files_put_warning(builder, subject);
}

void view_files_fill_file(rows *builder, const void *subject) {
    const view_files_subject *view_subject = subject;
    if (view_subject->answered->result == INVOICES_RESULT_UNCHANGED) {
        view_files_put_known(builder, view_subject);
        return;
    }
    view_files_put_added(builder, view_subject);
}

void view_files_fill_file_refused(rows *builder, const void *subject) {
    const view_files_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->refusal;
    rows_begin(builder, VIEW_FILES_SHAPE_HEAD);
    if (reason != INVOICES_REJECT_FULL) {
        view_files_put_refusal(builder, "the file", reason);
        return;
    }
    rows_literal(builder, "Refused: the invoice list is full (");
    view_files_put_number(builder, MONEY_INVOICES_CAP);
    rows_literal(builder, " files); nothing changed.\n");
}
