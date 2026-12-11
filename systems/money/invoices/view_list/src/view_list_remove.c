#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

static bool view_list_elsewhere_noted(const view_list_subject *subject, uint32_t invoice) {
    return invoices_lines_text(&subject->world, invoice, INVOICES_FIELD_PERSON_NOTE).len > 0 ||
           invoices_lines_text_missing(&subject->world, invoice, INVOICES_FIELD_PERSON_NOTE);
}

static void view_list_put_was_paid(rows *builder, const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    if (answered->entry != 0u && invoices_lines_entry_live(&subject->world, answered->entry)) {
        rows_literal(builder, "paid in cash (cash entry ");
        invoices_lines_put_id(builder, answered->entry);
        rows_literal(builder, ")");
    } else if (answered->entry == 0u && view_list_elsewhere_noted(subject, answered->invoice)) {
        rows_literal(builder, "paid elsewhere: ");
        invoices_lines_put_note(builder, &subject->world, answered->invoice, INVOICES_FIELD_PERSON_NOTE);
    } else {
        rows_literal(builder, "paid on the document");
    }
}

static void view_list_put_was_unpaid(rows *builder, const invoices_answered_list *answered) {
    rows_literal(builder, "unpaid");
    if (answered->entry != 0u) {
        rows_literal(builder, "; cash entry ");
        invoices_lines_put_id(builder, answered->entry);
        rows_literal(builder, " was voided");
    } else {
        rows_literal(builder, "; request ");
        invoices_lines_put_id(builder, answered->request);
        rows_literal(builder, " was cancelled");
    }
}

static void view_list_put_was(rows *builder, const view_list_subject *subject) {
    uint8_t before = subject->answered->pay_before;
    if (before == INVOICES_PAY_NOT_PAYABLE) {
        rows_literal(builder, "credit note, nothing to pay");
    } else if (before == INVOICES_PAY_UNPAID) {
        view_list_put_was_unpaid(builder, subject->answered);
    } else {
        view_list_put_was_paid(builder, subject);
    }
}

void view_list_fill_unlink(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    uint32_t invoice = view_subject->answered->invoice;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    rows_literal(builder, "Unlinked invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, "; it was ");
    view_list_put_was(builder, view_subject);
    rows_literal(builder, ".\n");
    invoices_lines_put_invoice_line(builder, &view_subject->world, invoice);
    invoices_lines_put_warning(builder, &view_subject->world);
}

void view_list_fill_unlink_refused(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->refusal;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (reason == INVOICES_REJECT_NOT_LINKED) {
        rows_literal(builder, "Refused: invoice ");
        invoices_lines_put_id(builder, view_subject->answered->invoice);
        rows_literal(builder, " has no payment link; nothing changed.\n");
    } else if (reason == INVOICES_REJECT_REQUEST_ACTIVE) {
        view_list_put_request_active(builder, view_subject, false);
    } else {
        view_list_put_refusal(builder, "the link", reason);
    }
}

void view_list_fill_mark(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    const invoices_answered_list *answered = view_subject->answered;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    rows_literal(builder, "Marked invoice ");
    invoices_lines_put_id(builder, answered->invoice);
    rows_literal(builder, " as not an invoice.\n");
    invoices_lines_put_file_line(builder, &view_subject->world, answered->invoice);
    if ((answered->flags & INVOICES_LIST_TEXT_INCOMPLETE) != 0) {
        rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
        rows_literal(builder, "Warning: the reason was not recorded completely.\n");
    }
    invoices_lines_put_warning(builder, &view_subject->world);
}

static void view_list_put_already_marked(rows *builder, const view_list_subject *subject) {
    uint32_t invoice = subject->answered->invoice;
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    rows_literal(builder, "Refused: invoice ");
    invoices_lines_put_id(builder, invoice);
    rows_literal(builder, " is already marked not an invoice (by ");
    invoices_lines_put_person(builder, &subject->world, record->decided_by);
    rows_literal(builder, " ");
    invoices_lines_put_time(builder, record->decided_utc);
    rows_literal(builder, ": ");
    invoices_lines_put_note(builder, &subject->world, invoice, INVOICES_FIELD_PERSON_NOTE);
    rows_literal(builder, "); nothing changed.\n");
}

void view_list_fill_mark_refused(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->refusal;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (reason == INVOICES_REJECT_LINKED) {
        rows_literal(builder, "Refused: invoice ");
        invoices_lines_put_id(builder, view_subject->answered->invoice);
        rows_literal(builder, " has a payment link (");
        invoices_lines_put_pay(builder, &view_subject->world, view_subject->answered->invoice);
        rows_literal(builder, "); unlink it first. Nothing changed.\n");
    } else if (reason == INVOICES_REJECT_ALREADY_MARKED) {
        view_list_put_already_marked(builder, view_subject);
    } else {
        view_list_put_refusal(builder, "the mark", reason);
    }
}
