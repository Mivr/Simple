#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

void view_files_fill_bad_arguments(rows *builder, const void *subject) {
    const view_files_subject *view_subject = subject;
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    invoices_lines_put_user(builder, view_subject->text);
    rows_literal(builder, "\n");
}

void view_files_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, INVOICES_LINES_SHAPE_TEXT);
    rows_literal(builder, "the invoice list is not available.\n");
}

void view_files_put_refusal(rows *builder, const char *what, uint8_t reason) {
    if (reason == INVOICES_REJECT_TEXTS_FULL) {
        rows_literal(builder, "Refused: the invoice text space is full; nothing changed.\n");
        return;
    }
    rows_literal(builder, "Refused: ");
    rows_literal(builder, what);
    rows_literal(builder, " is not valid (reason ");
    invoices_lines_put_number(builder, reason);
    rows_literal(builder, "); nothing changed.\n");
}
