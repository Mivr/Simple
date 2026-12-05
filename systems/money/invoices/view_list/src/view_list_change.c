#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

static void view_list_put_corrected(rows *builder, const invoices_answered_list *answered) {
    if (answered->result == INVOICES_RESULT_UNCHANGED) {
        rows_literal(builder, "Nothing to correct: invoice ");
        invoices_lines_put_id(builder, answered->invoice);
        rows_literal(builder, " already has these values.\n");
        return;
    }
    rows_literal(builder, "Corrected invoice ");
    invoices_lines_put_id(builder, answered->invoice);
    rows_literal(builder, ": ");
    invoices_lines_put_field_names(builder, answered->given);
    rows_literal(builder, (answered->flags & INVOICES_LIST_WAS_MARKED) != 0
                              ? ". It was marked not an invoice; it is an invoice again.\n"
                              : ".\n");
}

void view_list_fill_correct(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    const invoices_answered_list *answered = view_subject->answered;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    view_list_put_corrected(builder, answered);
    invoices_lines_put_invoice_line(builder, &view_subject->world, answered->invoice);
    if ((answered->flags & INVOICES_LIST_IBANS_FULL) != 0) invoices_lines_put_iban_warning(builder);
    invoices_lines_put_checks(builder, &view_subject->world, answered->invoice);
    if (answered->result == INVOICES_RESULT_DONE) invoices_lines_put_warning(builder, &view_subject->world);
}

void view_list_fill_correct_refused(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (view_subject->answered->refusal == INVOICES_REJECT_REQUEST_ACTIVE) {
        view_list_put_request_active(builder, view_subject, true);
        return;
    }
    view_list_put_refusal(builder, "the correction", view_subject->answered->refusal);
}

static void view_list_put_linked(rows *builder, const invoices_answered_list *answered) {
    if (answered->result == INVOICES_RESULT_UNCHANGED) {
        rows_literal(builder, "Already linked; nothing changed.\n");
    } else if (answered->entry != 0u) {
        rows_literal(builder, "Linked invoice ");
        invoices_lines_put_id(builder, answered->invoice);
        rows_literal(builder, " to cash entry ");
        invoices_lines_put_id(builder, answered->entry);
        rows_literal(builder, ": paid in cash.\n");
    } else {
        rows_literal(builder, "Marked invoice ");
        invoices_lines_put_id(builder, answered->invoice);
        rows_literal(builder, " as paid elsewhere.\n");
    }
}

void view_list_fill_link(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    const invoices_answered_list *answered = view_subject->answered;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    view_list_put_linked(builder, answered);
    invoices_lines_put_invoice_line(builder, &view_subject->world, answered->invoice);
    if (answered->entry != 0u) view_list_put_entry_check(builder, view_subject, answered->entry);
    if ((answered->flags & INVOICES_LIST_TEXT_INCOMPLETE) != 0) {
        rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
        rows_literal(builder, "Warning: the note was not recorded completely.\n");
    }
    if (answered->result == INVOICES_RESULT_DONE) invoices_lines_put_warning(builder, &view_subject->world);
}

static void view_list_put_not_payable(rows *builder, const view_list_subject *subject) {
    uint32_t invoice = subject->answered->invoice;
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    bool read = money_invoices_state_of(subject->world.invoices, invoice) == INVOICES_READ;
    rows_literal(builder, "Refused: invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, " is not a read invoice that can be paid (");
    if (read && record->kind == INVOICES_KIND_CREDIT_NOTE) {
        rows_literal(builder, "a credit note");
    } else {
        invoices_lines_put_state(builder, &subject->world, invoice);
    }
    rows_literal(builder, "); nothing changed.\n");
}

static void view_list_put_already_linked(rows *builder, const view_list_subject *subject) {
    rows_literal(builder, "Refused: invoice ");
    invoices_lines_put_id(builder, subject->answered->invoice);
    rows_literal(builder, " is already ");
    invoices_lines_put_pay(builder, &subject->world, subject->answered->invoice);
    rows_literal(builder, "; unlink it first with unlink_invoice_payment. Nothing changed.\n");
}

void view_list_fill_link_refused(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->refusal;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (reason == INVOICES_REJECT_NOT_PAYABLE) {
        view_list_put_not_payable(builder, view_subject);
    } else if (reason == INVOICES_REJECT_UNUSABLE) {
        rows_literal(builder, "Refused: cash entry ");
        invoices_lines_put_id(builder, view_subject->answered->entry);
        rows_literal(builder, " is voided or is not cash taken out; nothing changed.\n");
    } else if (reason == INVOICES_REJECT_ALREADY_LINKED) {
        view_list_put_already_linked(builder, view_subject);
    } else {
        view_list_put_refusal(builder, "the link", reason);
    }
}
