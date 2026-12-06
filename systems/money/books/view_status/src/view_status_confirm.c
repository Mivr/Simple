#include <stdint.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

static void view_status_put_subject(rows *builder, const view_status_subject *subject) {
    const books_answered *answered = subject->answered;
    if (answered->mark_subject == 0u) return;
    rows_literal(builder, " for ");
    if (answered->checklist_item == BOOKS_ITEM_STATEMENTS) {
        view_status_put_account(builder, subject->reads.bank, answered->mark_subject);
        return;
    }
    view_status_put_device(builder, subject->reads.fiscal, answered->mark_subject);
    if (answered->report == BOOKS_REPORT_BOTH) return;
    rows_literal(builder, " (");
    view_status_put_kind(builder, answered->report);
    rows_literal(builder, " report)");
}

static void view_status_put_item_of_month(rows *builder, const books_answered *answered) {
    view_status_put_item_name(builder, answered->checklist_item);
    rows_literal(builder, " of ");
    words_put_month(builder, VIEW_STATUS_KEY_DATE, answered->month_day);
}

static void view_status_put_marked(rows *builder, const view_status_subject *subject) {
    const books_answered *answered = subject->answered;
    if (answered->mark == BOOKS_MARK_CONFIRM) {
        rows_literal(builder, "Confirmed ");
        view_status_put_item_of_month(builder, answered);
    } else if (answered->mark == BOOKS_MARK_WAIVE) {
        rows_literal(builder, "Waived ");
        view_status_put_item_of_month(builder, answered);
        view_status_put_subject(builder, subject);
        rows_literal(builder, ": ");
        rows_text(builder, VIEW_STATUS_KEY_NOTE, subject->text);
    } else {
        rows_literal(builder, answered->what == BOOKS_MARK_CONFIRM ? "Withdrew the confirmation of " : "Withdrew the waiver of ");
        view_status_put_item_of_month(builder, answered);
        view_status_put_subject(builder, subject);
    }
    rows_literal(builder, ".\n");
}

void view_status_fill_confirm(rows *builder, const void *subject) {
    const view_status_subject *held = subject;
    const books_answered *answered = held->answered;
    view_status_refusal refusal = view_status_refusal_of(answered, VIEW_STATUS_OBJECT_MARK);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_status_put_refusal(builder, &refusal);
        return;
    }
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        rows_literal(builder, "Unchanged.\n");
    } else {
        view_status_put_marked(builder, held);
    }
    if (held->listed != 0u && answered->checklist_item >= 1u && answered->checklist_item <= VIEW_STATUS_ITEMS) {
        view_status_put_item_line(builder, held, answered->checklist_item);
    }
}
