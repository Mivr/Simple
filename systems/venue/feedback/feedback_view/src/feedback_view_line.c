#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

bool feedback_view_recent(const feedback_view_subject *subject, int64_t utc) {
    return subject->time_known && utc >= subject->now - FEEDBACK_VIEW_RECENT_S;
}

static bool feedback_view_complete(const feedback_view_subject *subject, uint32_t request) {
    return requests_title_complete(subject->book, request) && requests_body_complete(subject->book, request);
}

static void feedback_view_put_state(rows *builder, uint32_t request, const requests_entry *entry) {
    feedback_view_put_id(builder, request);
    rows_literal(builder, " ");
    rows_literal(builder, feedback_view_kind_word(entry->kind));
    rows_literal(builder, " ");
    feedback_view_put_status_of(builder, entry);
    rows_literal(builder, " since ");
    feedback_view_put_date(builder, entry->changed_utc);
    if (entry->prev_status == 0) return;
    rows_literal(builder, " (was ");
    rows_literal(builder, feedback_view_status_word(entry->kind, entry->prev_status));
    rows_literal(builder, ")");
}

static void feedback_view_put_marks(rows *builder, const feedback_view_subject *subject, uint32_t request,
                                    const requests_entry *entry) {
    if (feedback_view_recent(subject, entry->created_utc)) rows_literal(builder, " NEW");
    if (entry->prev_status != 0 && feedback_view_recent(subject, entry->changed_utc)) rows_literal(builder, " MOVED");
    if (!feedback_view_complete(subject, request)) rows_literal(builder, " INCOMPLETE");
}

void feedback_view_put_title(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    if (!requests_title_complete(subject->book, request)) {
        rows_literal(builder, "(title not fully received)");
        return;
    }
    rows_text(builder, FEEDBACK_VIEW_KEY_TITLE, requests_title(subject->book, request));
}

static void feedback_view_put_comment_count(rows *builder, const requests_entry *entry) {
    if (entry->n_comments == 0) {
        rows_literal(builder, "no comments");
        return;
    }
    words_put_count(builder, FEEDBACK_VIEW_KEY_COUNT, entry->n_comments, &(words_noun){"comment", "comments"});
    rows_literal(builder, ", last ");
    feedback_view_put_date(builder, entry->commented_utc);
}

void feedback_view_put_line(rows *builder, const feedback_view_subject *subject, uint32_t request) {
    const requests_entry *entry = requests_get(subject->book, request);
    if (entry == NULL) return;
    rows_begin(builder, FEEDBACK_VIEW_SHAPE_LINE);
    feedback_view_put_state(builder, request, entry);
    feedback_view_put_marks(builder, subject, request, entry);
    rows_literal(builder, ": ");
    feedback_view_put_title(builder, subject, request);
    rows_literal(builder, " | by ");
    feedback_view_put_name(builder, subject->people, entry->author);
    rows_literal(builder, " on ");
    feedback_view_put_date(builder, entry->created_utc);
    rows_literal(builder, " | ");
    feedback_view_put_comment_count(builder, entry);
    rows_literal(builder, "\n");
}
