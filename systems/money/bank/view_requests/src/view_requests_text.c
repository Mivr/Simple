#include "systems/money/bank/view_requests/src/view_requests_glue.h"

void view_requests_fill_bad_arguments(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    rows_begin(builder, BANK_LINES_SHAPE_TEXT);
    rows_text(builder, BANK_LINES_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_requests_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, BANK_LINES_SHAPE_TEXT);
    rows_literal(builder, "the bank tools are not available.\n");
}

void view_requests_fill_not_recorded(rows *builder, const void *subject) {
    const view_requests_subject *held = subject;
    uint16_t tool = held->answered->call.ticket.tool;
    rows_begin(builder, BANK_LINES_SHAPE_TEXT);
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT) {
        rows_literal(builder, "Not requested");
    } else {
        rows_literal(builder, tool == VIEW_REQUESTS_TOOL_MARK_PAID ? "Not marked" : "Not cancelled");
    }
    rows_literal(builder, ": the change could not be recorded.\n");
}
