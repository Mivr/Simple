#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

static const char *const view_files_outcome_words[INVOICES_SKIPPED + 1] = {
    [INVOICES_READ] = "read", [INVOICES_UNREADABLE] = "unreadable", [INVOICES_NOT_INVOICE] = "not an invoice",
    [INVOICES_SKIPPED] = "skipped"};

static void view_files_put_head(rows *builder, const invoices_answered_files *answered) {
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (answered->result == INVOICES_RESULT_UNCHANGED) {
        rows_literal(builder, "Already recorded; nothing changed.\n");
        return;
    }
    rows_literal(builder, "Recorded the reading of invoice ");
    invoices_lines_put_id(builder, answered->invoice);
    rows_literal(builder, ": ");
    rows_literal(builder, view_files_outcome_words[answered->reading_state]);
    rows_literal(builder, ".\n");
}

void view_files_fill_reading(rows *builder, const void *subject) {
    const view_files_subject *view_subject = subject;
    const invoices_answered_files *answered = view_subject->answered;
    view_files_put_head(builder, answered);
    invoices_lines_put_invoice_line(builder, &view_subject->world, answered->invoice);
    if ((answered->flags & INVOICES_FILES_IBANS_FULL) != 0u) invoices_lines_put_iban_warning(builder);
    invoices_lines_put_checks(builder, &view_subject->world, answered->invoice);
    if (answered->result == INVOICES_RESULT_DONE) invoices_lines_put_warning(builder, &view_subject->world);
}

static void view_files_put_decided(rows *builder, uint32_t invoice) {
    rows_literal(builder, "Refused: a person already corrected or marked invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, "; a reading is no longer taken. Nothing changed.\n");
}

static void view_files_put_already(rows *builder, const view_files_subject *subject) {
    rows_literal(builder, "Refused: invoice ");
    invoices_lines_put_id(builder, subject->answered->invoice);
    rows_literal(builder, " was already read (");
    invoices_lines_put_state(builder, &subject->world, subject->answered->invoice);
    rows_literal(builder, "); a different reading cannot replace it. A person can correct it with correct_invoice. Nothing changed.\n");
}

void view_files_fill_reading_refused(rows *builder, const void *subject) {
    const view_files_subject *view_subject = subject;
    const invoices_answered_files *answered = view_subject->answered;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (answered->refusal == INVOICES_REJECT_PERSON_DECIDED) {
        view_files_put_decided(builder, answered->invoice);
    } else if (answered->refusal == INVOICES_REJECT_ALREADY_READ) {
        view_files_put_already(builder, view_subject);
    } else {
        view_files_put_refusal(builder, "the reading", answered->refusal);
    }
}
