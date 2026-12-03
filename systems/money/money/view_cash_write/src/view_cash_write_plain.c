#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

void view_cash_write_fill_text(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_TEXT);
    rows_text(builder, VIEW_CASH_WRITE_KEY_TEXT, view_subject->text);
    rows_literal(builder, "\n");
}

static const char *view_cash_write_not_recorded(uint16_t tool) {
    if (tool == MONEY_TOOL_ADD_CASH_ENTRY || tool == MONEY_TOOL_BOOK_TILL_CASH) {
        return "Not added: the change could not be recorded.\n";
    }
    if (tool == MONEY_TOOL_VOID_CASH_ENTRY) return "Not voided: the change could not be recorded.\n";
    return "Not recorded: the change could not be recorded.\n";
}

void view_cash_write_fill_broken(rows *builder, const void *subject) {
    const view_cash_write_subject *view_subject = subject;
    rows_begin(builder, VIEW_CASH_WRITE_SHAPE_TEXT);
    rows_literal(builder, view_cash_write_not_recorded(view_subject->answered->call.ticket.tool));
}
