#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

void feedback_view_fill_bad_arguments(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    core_str_t text = view_subject->text;
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_TEXT);
    rows_text(builder, FEEDBACK_VIEW_KEY_TEXT, text);
    if (text.len == 0 || text.ptr[text.len - 1] != '\n') rows_literal(builder, "\n");
}

void feedback_view_fill_broken(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    uint16_t tool = view_subject->answered->call.ticket.tool;
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_TEXT);
    if (tool == FEEDBACK_TOOL_LIST_REQUESTS || tool == FEEDBACK_TOOL_GET_REQUEST) {
        rows_literal(builder, "the requests are not available\n");
    } else {
        rows_literal(builder, "the server could not store the change; nothing was changed\n");
    }
}

void feedback_view_fill_offset(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    size_t total = feedback_view_list_total(view_subject);
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_TEXT);
    rows_literal(builder, "offset must be an integer from 0 to ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_OFFSET, total > 0 ? total - 1 : 0);
    rows_literal(builder, "\n");
}

void feedback_view_fill_comments_from(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_TEXT);
    rows_literal(builder, "comments_from must be an integer from 1 to ");
    rows_unsigned(builder, FEEDBACK_VIEW_KEY_FROM, feedback_view_comments_highest(view_subject));
    rows_literal(builder, "\n");
}
