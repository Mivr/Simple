#include "systems/venue/feedback/feedback_view/tests/feedback_view_model.h"

static bool recent(const model_case *current, int64_t utc) {
    return current->time_known && utc >= current->now - MODEL_RECENT;
}

static void put_marks(const model_case *current, model_text *out, const requests_entry *entry) {
    if (recent(current, entry->created_utc)) model_put_text(out, " NEW");
    if (entry->prev_status != 0 && recent(current, entry->changed_utc)) model_put_text(out, " MOVED");
    if (!model_title_whole(entry) || !model_body_whole(current->book, entry)) model_put_text(out, " INCOMPLETE");
}

static void put_state(model_text *out, uint32_t request, const requests_entry *entry) {
    model_put_id(out, request);
    model_put_text(out, entry->kind == FEEDBACK_KIND_BUG ? " bug " : " feature ");
    model_put_status(out, entry);
    model_put_text(out, " since ");
    feedback_view_model_put_date(out, entry->changed_utc);
    if (entry->prev_status == 0) return;
    model_put_text(out, " (was ");
    model_put_text(out, model_status_name(entry->kind, entry->prev_status));
    model_put_text(out, ")");
}

static void put_comment_count(model_text *out, const requests_entry *entry) {
    if (entry->n_comments == 0) {
        model_put_text(out, "no comments\n");
        return;
    }
    model_put_counted(out, entry->n_comments, "comment", "comments");
    model_put_text(out, ", last ");
    feedback_view_model_put_date(out, entry->commented_utc);
    model_put_text(out, "\n");
}

void model_put_line(const model_case *current, model_text *out, uint32_t request) {
    const requests_entry *entry = feedback_view_model_find(current, request);
    if (entry == NULL) return;
    put_state(out, request, entry);
    put_marks(current, out, entry);
    model_put_text(out, ": ");
    if (model_title_whole(entry)) feedback_view_model_put(out, entry->title, entry->title_len);
    else model_put_text(out, "(title not fully received)");
    model_put_text(out, " | by ");
    model_put_name(current, out, entry->author);
    model_put_text(out, " on ");
    feedback_view_model_put_date(out, entry->created_utc);
    model_put_text(out, " | ");
    put_comment_count(out, entry);
}
