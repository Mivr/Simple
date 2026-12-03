#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

static void feedback_view_head(rows *builder, const char *words, uint32_t request) {
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_HEAD);
    rows_literal(builder, words);
    feedback_view_put_id(builder, request);
}

static void feedback_view_finish(rows *builder, const feedback_view_subject *subject, const char *whole) {
    rows_literal(builder, whole);
    feedback_view_put_line(builder, subject, subject->answered->request);
}

void feedback_view_fill_added(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    uint32_t request = view_subject->answered->request;
    feedback_view_head(builder, "Added ", request);
    if (view_subject->answered->missing == 0) {
        feedback_view_finish(builder, view_subject, ".\n");
        return;
    }
    rows_literal(builder, ", but its text was not fully stored; call edit_request with id ");
    feedback_view_put_id(builder, request);
    feedback_view_finish(builder, view_subject, " and the same title and body to send it again.\n");
}

void feedback_view_fill_commented(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    feedback_view_head(builder, "Comment added to ", view_subject->answered->request);
    if (view_subject->answered->missing == 0) {
        feedback_view_finish(builder, view_subject, ".\n");
        return;
    }
    feedback_view_finish(builder, view_subject, ", but its text was not fully stored; add it again with comment_on_request.\n");
}

static const char *feedback_view_edited_fields(uint8_t edits) {
    if (edits == FEEDBACK_EDITS_ALL) return "the title and the body";
    return edits == FEEDBACK_EDITS_TITLE ? "the title" : "the body";
}

void feedback_view_fill_edited(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    uint8_t edits = 0;
    feedback_view_head(builder, "Edited ", view_subject->answered->request);
    if (view_subject->answered->missing != 0) {
        feedback_view_finish(builder, view_subject, ", but the new text was not fully stored; call edit_request again with the same text.\n");
        return;
    }
    (void)feedback_view_edit_bits(view_subject, &edits);
    rows_literal(builder, " (");
    rows_literal(builder, feedback_view_edited_fields(edits));
    feedback_view_finish(builder, view_subject, ").\n");
}

void feedback_view_fill_withdrawn(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    feedback_view_head(builder, "Withdrawn ", view_subject->answered->request);
    feedback_view_finish(builder, view_subject, ".\n");
}

void feedback_view_fill_moved(rows *builder, const void *subject) {
    const feedback_view_subject *view_subject = subject;
    uint32_t request = view_subject->answered->request;
    const requests_entry *entry = requests_get(view_subject->book, request);
    feedback_view_head(builder, "Status of ", request);
    rows_literal(builder, ": ");
    rows_literal(builder, feedback_view_status_word(entry->kind, entry->prev_status));
    rows_literal(builder, " -> ");
    feedback_view_put_status_of(builder, entry);
    feedback_view_finish(builder, view_subject, ".\n");
}

bool feedback_view_edit_bits(const feedback_view_subject *subject, uint8_t *edits) {
    const requests_change *changes[1];
    requests_page page = {.skip = 0, .room = 0, .total = 0};
    size_t total;
    (void)requests_changes(subject->book, subject->answered->request, changes, &page);
    total = page.total;
    if (total == 0) return false;
    page = (requests_page){.skip = total - 1, .room = 1, .total = 0};
    if (requests_changes(subject->book, subject->answered->request, changes, &page) != 1) return false;
    *edits = changes[0]->edits;
    return changes[0]->edits != 0;
}
