#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

void view_list_fill_bad_arguments(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    rows_begin(builder, VIEW_LIST_SHAPE_TEXT);
    view_list_put_user(builder, view_subject->text);
    rows_literal(builder, "\n");
}

void view_list_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_LIST_SHAPE_TEXT);
    rows_literal(builder, "the invoice list is not available.\n");
}

void view_list_put_refusal(rows *builder, const char *what, uint8_t reason) {
    if (reason == INVOICES_REJECT_TEXTS_FULL) {
        rows_literal(builder, "Refused: the invoice text space is full; nothing changed.\n");
        return;
    }
    rows_literal(builder, "Refused: ");
    rows_literal(builder, what);
    rows_literal(builder, " is not valid (reason ");
    view_list_put_number(builder, reason);
    rows_literal(builder, "); nothing changed.\n");
}

void view_list_put_request_active(rows *builder, const view_list_subject *subject, bool in_request_words) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, subject->answered->invoice);
    rows_literal(builder, "Refused: invoice ");
    view_list_put_id(builder, subject->answered->invoice);
    rows_literal(builder, " is in payment request ");
    view_list_put_id(builder, record->paid_ref);
    rows_literal(builder, in_request_words ? " (" : ", which is ");
    view_list_put_request_word(builder, view_list_request_status(subject, record->paid_ref));
    if (in_request_words) {
        rows_literal(builder, "); its supplier EIK, IBAN, gross, currency and kind cannot change while it stands. Nothing changed.\n");
    } else {
        rows_literal(builder, "; cancel the request in the bank tools first. Nothing changed.\n");
    }
}
