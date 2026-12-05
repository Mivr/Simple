#include "systems/club/feedback/requests/requests.h"
#include "tools/dump/old/dump_old.h"

static void request_head(dump_old_writer *writer, const requests_entry_t *entry, uint32_t number) {
    dump_old_begin(writer, "feedback.request");
    dump_old_unsigned(writer, "id", number);
    dump_old_unsigned(writer, "kind", entry->kind);
    dump_old_unsigned(writer, "status", entry->status);
    dump_old_unsigned(writer, "prev_status", entry->prev_status);
    dump_old_unsigned(writer, "author", entry->author);
    dump_old_unsigned(writer, "changed_by", entry->changed_by);
    dump_old_unsigned(writer, "duplicate_of", entry->duplicate_of);
    dump_old_signed(writer, "created", entry->created_utc);
    dump_old_signed(writer, "changed", entry->changed_utc);
    dump_old_signed(writer, "edited", entry->edited_utc);
    dump_old_signed(writer, "commented", entry->commented_utc);
    dump_old_unsigned(writer, "comments", entry->n_comments);
}

static void print_request(dump_old_writer *writer, const requests_slice_t *list, const requests_bodies_t *bodies,
                          uint32_t number) {
    request_head(writer, requests_get(list, number), number);
    dump_old_unsigned(writer, "title_complete", requests_title_complete(list, number) ? 1u : 0u);
    dump_old_string(writer, "title", requests_title(list, number));
    dump_old_unsigned(writer, "body_complete", requests_body_complete(bodies, number) ? 1u : 0u);
    dump_old_string(writer, "body", requests_body(bodies, number));
    dump_old_end(writer);
}

static void print_comment(dump_old_writer *writer, const requests_comment_entry_t *comment, size_t index) {
    dump_old_begin(writer, "feedback.comment");
    dump_old_unsigned(writer, "id", index + 1u);
    dump_old_unsigned(writer, "request", comment->request);
    dump_old_unsigned(writer, "author", comment->author);
    dump_old_signed(writer, "at", comment->at);
    dump_old_unsigned(writer, "complete", requests_comment_complete(comment) ? 1u : 0u);
    dump_old_string(writer, "text", requests_comment_text(comment));
    dump_old_end(writer);
}

static void print_change(dump_old_writer *writer, const requests_change_t *change, size_t index) {
    size_t note = change->note_len < REQUESTS_NOTE_MAX ? change->note_len : REQUESTS_NOTE_MAX;
    dump_old_begin(writer, "feedback.change");
    dump_old_unsigned(writer, "index", index + 1u);
    dump_old_unsigned(writer, "request", change->request);
    dump_old_signed(writer, "at", change->at);
    dump_old_unsigned(writer, "by", change->by);
    dump_old_unsigned(writer, "from", change->from);
    dump_old_unsigned(writer, "status", change->status);
    dump_old_unsigned(writer, "duplicate_of", change->duplicate_of);
    dump_old_unsigned(writer, "edits", change->edits);
    dump_old_string(writer, "note", (core_str_t){change->note, note});
    dump_old_end(writer);
}

static void print_requests(dump_old_writer *writer, const requests_slice_t *list, const requests_bodies_t *bodies) {
    for (uint32_t number = 1; requests_get(list, number) != NULL && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_request(writer, list, bodies, number);
    }
}

static void print_comments(dump_old_writer *writer, const requests_comments_t *comments) {
    size_t count = comments->n_comments < REQUESTS_COMMENTS_CAP ? comments->n_comments : REQUESTS_COMMENTS_CAP;
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        print_comment(writer, &comments->comment[index], index);
    }
}

static void print_changes(dump_old_writer *writer, const requests_history_t *history) {
    size_t count = history->n_changes < REQUESTS_CHANGES_CAP ? history->n_changes : REQUESTS_CHANGES_CAP;
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        print_change(writer, &history->change[index], index);
    }
}

void dump_old_feedback(dump_old_writer *writer) {
    const requests_slice_t *list = dump_old_slice(writer, REQUESTS_SLICE_LIST, sizeof(requests_slice_t));
    const requests_bodies_t *bodies = dump_old_slice(writer, REQUESTS_SLICE_BODIES, sizeof(requests_bodies_t));
    const requests_comments_t *comments = dump_old_slice(writer, REQUESTS_SLICE_COMMENTS, sizeof(requests_comments_t));
    const requests_history_t *history = dump_old_slice(writer, REQUESTS_SLICE_HISTORY, sizeof(requests_history_t));
    if (history == NULL || comments == NULL || bodies == NULL || list == NULL) return;
    print_requests(writer, list, bodies);
    print_comments(writer, comments);
    print_changes(writer, history);
    dump_old_begin(writer, "feedback.counts");
    dump_old_unsigned(writer, "requests", list->n_requests);
    dump_old_unsigned(writer, "comments", comments->n_comments);
    dump_old_unsigned(writer, "changes", history->n_changes);
    dump_old_unsigned(writer, "rejected", list->n_rejected);
    dump_old_end(writer);
}
