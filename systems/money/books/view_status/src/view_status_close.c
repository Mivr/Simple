#include <stdint.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

static void view_status_put_figures(rows *builder, const books_month_figures *figures) {
    rows_literal(builder, "Figures stored: bank net ");
    view_status_put_euro(builder, figures->bank_net_cents);
    rows_literal(builder, "; cash net ");
    view_status_put_euro(builder, figures->cash_net_cents);
    rows_literal(builder, "; invoices ");
    view_status_put_euro(builder, figures->invoices_euro_cents);
    rows_literal(builder, "; receipts ");
    view_status_put_euro(builder, figures->receipts_cents);
    rows_literal(builder, "; fiscal ");
    view_status_put_euro(builder, figures->fiscal_cents);
    rows_literal(builder, "; undocumented ");
    view_status_put_euro(builder, figures->undocumented_cents);
    rows_literal(builder, "; shift pay ");
    view_status_put_euro(builder, figures->shift_pay_cents);
    rows_literal(builder, ".\n");
}

static void view_status_put_closed(rows *builder, const view_status_subject *subject) {
    const monthend_month_row *row = monthend_month_of(subject->reads.months, subject->answered->month_day);
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    rows_literal(builder, "Closed ");
    view_status_put_month(builder, subject->answered->month_day);
    rows_literal(builder, ".\n");
    if (row != NULL) view_status_put_figures(builder, &row->figures);
    rows_literal(builder, "Build the package with the pack program, send it, then confirm package_sent.\n");
}

void view_status_fill_close(rows *builder, const void *subject) {
    const view_status_subject *held = subject;
    const books_answered *answered = held->answered;
    view_status_refusal refusal = view_status_refusal_of(answered, VIEW_STATUS_OBJECT_CLOSE);
    if (answered->outcome == BOOKS_OUTCOME_DONE) {
        view_status_put_closed(builder, held);
    } else if (answered->reason == BOOKS_MONTHEND_REJECT_NOT_MARKED) {
        view_status_put_not_ready(builder, &refusal);
    } else {
        view_status_put_refusal(builder, &refusal);
    }
}

void view_status_fill_close_broken(rows *builder, const void *subject) {
    const view_status_subject *held = subject;
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    if (held->listed == 0u) {
        rows_literal(builder, "Refused: the checklist could not be computed.\n");
    } else if (held->figured == 0u) {
        rows_literal(builder, "Refused: the figures could not be computed; nothing changed.\n");
    } else {
        rows_literal(builder, "the month-end tools are not available.\n");
    }
}

static void view_status_put_reopened(rows *builder, const view_status_subject *subject) {
    const books_answered *answered = subject->answered;
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    rows_literal(builder, "Reopened ");
    view_status_put_month(builder, answered->month_day);
    rows_literal(builder, " (reopen ");
    view_status_put_number(builder, answered->reopens);
    rows_literal(builder, "): ");
    rows_text(builder, VIEW_STATUS_KEY_NOTE, subject->text);
    rows_literal(builder, ".\nThe package of ");
    view_status_put_month(builder, answered->month_day);
    rows_literal(builder, " is out of date: fix the books, close the month again and send the new package.\n");
}

void view_status_fill_reopen(rows *builder, const void *subject) {
    const view_status_subject *held = subject;
    view_status_refusal refusal = view_status_refusal_of(held->answered, VIEW_STATUS_OBJECT_REOPEN);
    if (held->answered->outcome == BOOKS_OUTCOME_DONE) {
        view_status_put_reopened(builder, held);
    } else {
        view_status_put_refusal(builder, &refusal);
    }
}
