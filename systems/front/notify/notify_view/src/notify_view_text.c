#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

void notify_view_fill_bad_arguments(rows *builder, const void *subject) {
    const notify_view_subject *view_subject = subject;
    core_str_t text = view_subject->text;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_TEXT);
    rows_text(builder, NOTIFY_VIEW_KEY_TEXT, text);
    if (text.len == 0 || text.ptr[text.len - 1] != '\n') rows_literal(builder, "\n");
}

void notify_view_fill_broken(rows *builder, const void *subject) {
    const notify_view_subject *view_subject = subject;
    bool available = view_subject->list != NULL && view_subject->people != NULL;
    bool listing = view_subject->answered->call.ticket.tool == NOTIFY_VIEW_TOOL_LIST_NOTIFICATIONS;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_TEXT);
    if (listing || !available) {
        rows_literal(builder, "notifications are not available.\n");
    } else {
        rows_literal(builder, "Not marked: the change could not be recorded.\n");
    }
}
