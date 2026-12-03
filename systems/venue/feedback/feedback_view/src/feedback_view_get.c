#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

void feedback_view_put_title_line(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    const requests_entry *entry = requests_get(subject->book, request);
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_HEAD);
    feedback_view_put_id(builder, request);
    rows_literal(builder, " ");
    rows_literal(builder, feedback_view_kind_word(entry->kind));
    rows_literal(builder, ": ");
    feedback_view_put_title(builder, subject, request);
    rows_literal(builder, "\n");
}

static void feedback_view_put_original(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    const requests_entry *original = requests_get(subject->book, entry->duplicate_of);
    if (entry->status != FEEDBACK_STATUS_DUPLICATE || original == NULL) return;
    rows_literal(builder, " (now ");
    feedback_view_put_status_of(builder, original);
    rows_literal(builder, ")");
}

static void feedback_view_put_status_line(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    rows_literal(builder, "Status: ");
    feedback_view_put_status_of(builder, entry);
    feedback_view_put_original(builder, subject, entry);
    rows_literal(builder, " since ");
    feedback_view_put_time(builder, entry->changed_utc);
    rows_literal(builder, ", set by ");
    feedback_view_put_name(builder, subject->people, entry->changed_by);
    rows_literal(builder, "\n");
}

static void feedback_view_put_author_line(rows *builder, const feedback_view_subject *subject, const requests_entry *entry) {
    rows_literal(builder, "Author: ");
    feedback_view_put_name(builder, subject->people, entry->author);
    rows_literal(builder, ", created ");
    feedback_view_put_time(builder, entry->created_utc);
    if (entry->edited_utc != 0) {
        rows_literal(builder, ", last edited ");
        feedback_view_put_time(builder, entry->edited_utc);
    }
    rows_literal(builder, "\n");
}

static void feedback_view_put_incomplete(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    bool title = requests_title_complete(subject->book, request);
    bool body = requests_body_complete(subject->book, request);
    if (title && body) return;
    rows_literal(builder, "INCOMPLETE: the ");
    if (!title && !body) {
        rows_literal(builder, "title and the body were not fully received; the author can send them again");
    } else {
        rows_literal(builder, title ? "body" : "title");
        rows_literal(builder, " was not fully received; the author can send it again");
    }
    rows_literal(builder, " with edit_request.\n");
}

static void feedback_view_put_body(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    core_str_t body = requests_body(subject->book, request);
    if (!requests_body_complete(subject->book, request)) {
        rows_literal(builder, "Body: not fully received\n");
    } else if (body.len == 0) {
        rows_literal(builder, "Body: none\n");
    } else {
        rows_literal(builder, "Body:\n  ");
        feedback_view_put_indented(builder, FEEDBACK_VIEW_KEY_BODY, body);
        rows_literal(builder, "\n");
    }
}

void feedback_view_fill_get(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    uint32_t request = view_subject->answered->request;
    const requests_entry *entry = requests_get(view_subject->book, request);
    feedback_view_put_title_line(builder, view_subject, request);
    feedback_view_put_status_line(builder, view_subject, entry);
    feedback_view_put_author_line(builder, view_subject, entry);
    feedback_view_put_incomplete(builder, view_subject, request);
    feedback_view_put_body(builder, view_subject, request);
    feedback_view_put_history(builder, view_subject, request);
    feedback_view_put_comments(builder, view_subject, request);
}
