#include "systems/venue/feedback/requests/requests.h"
#include "tools/dump/new/dump_new.h"

static void request_head(dump_new_writer *writer, const requests_entry *entry, uint32_t number) {
    dump_new_begin(writer, "feedback.request");
    dump_new_unsigned(writer, "id", number);
    dump_new_unsigned(writer, "kind", entry->kind);
    dump_new_unsigned(writer, "status", entry->status);
    dump_new_unsigned(writer, "prev_status", entry->prev_status);
    dump_new_unsigned(writer, "author", entry->author);
    dump_new_unsigned(writer, "changed_by", entry->changed_by);
    dump_new_unsigned(writer, "duplicate_of", entry->duplicate_of);
    dump_new_signed(writer, "created", entry->created_utc);
    dump_new_signed(writer, "changed", entry->changed_utc);
    dump_new_signed(writer, "edited", entry->edited_utc);
    dump_new_signed(writer, "commented", entry->commented_utc);
    dump_new_unsigned(writer, "comments", entry->n_comments);
}

static void print_request(dump_new_writer *writer, const requests_book *book, uint32_t number) {
    request_head(writer, requests_get(book, number), number);
    dump_new_unsigned(writer, "title_complete", requests_title_complete(book, number) ? 1u : 0u);
    dump_new_string(writer, "title", requests_title(book, number));
    dump_new_unsigned(writer, "body_complete", requests_body_complete(book, number) ? 1u : 0u);
    dump_new_string(writer, "body", requests_body(book, number));
    dump_new_end(writer);
}

static void print_comment(dump_new_writer *writer, const requests_book *book, size_t index) {
    const requests_comment_entry *comment = &book->comment[index];
    dump_new_begin(writer, "feedback.comment");
    dump_new_unsigned(writer, "id", index + 1u);
    dump_new_unsigned(writer, "request", comment->request);
    dump_new_unsigned(writer, "author", comment->author);
    dump_new_signed(writer, "at", comment->created_utc);
    dump_new_unsigned(writer, "complete", requests_comment_complete(comment) ? 1u : 0u);
    dump_new_string(writer, "text", requests_comment_text(book, comment));
    dump_new_end(writer);
}

static void print_change(dump_new_writer *writer, const requests_change *change, size_t index) {
    size_t note = change->note_len < FEEDBACK_NOTE_MAX ? change->note_len : FEEDBACK_NOTE_MAX;
    dump_new_begin(writer, "feedback.change");
    dump_new_unsigned(writer, "index", index + 1u);
    dump_new_unsigned(writer, "request", change->request);
    dump_new_signed(writer, "at", change->time_utc);
    dump_new_unsigned(writer, "by", change->person);
    dump_new_unsigned(writer, "from", change->from_status);
    dump_new_unsigned(writer, "status", change->status);
    dump_new_unsigned(writer, "duplicate_of", change->duplicate_of);
    dump_new_unsigned(writer, "edits", change->edits);
    dump_new_string(writer, "note", (core_str_t){change->note, note});
    dump_new_end(writer);
}

static void print_requests(dump_new_writer *writer, const requests_book *book) {
    for (uint32_t number = 1; requests_get(book, number) != NULL && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_request(writer, book, number);
    }
}

static void print_comments(dump_new_writer *writer, const requests_book *book) {
    size_t count = book->n_comments < FEEDBACK_COMMENTS_CAP ? book->n_comments : FEEDBACK_COMMENTS_CAP;
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) print_comment(writer, book, index);
}

static void print_changes(dump_new_writer *writer, const requests_book *book) {
    size_t count = book->n_changes < FEEDBACK_CHANGES_CAP ? book->n_changes : FEEDBACK_CHANGES_CAP;
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        print_change(writer, &book->change[index], index);
    }
}

void dump_new_feedback(dump_new_writer *writer) {
    const requests_book *book = dump_new_state_of(writer, "feedback.book", sizeof(requests_book));
    if (book == NULL) return;
    print_requests(writer, book);
    print_comments(writer, book);
    print_changes(writer, book);
    dump_new_begin(writer, "feedback.counts");
    dump_new_unsigned(writer, "requests", book->n_requests);
    dump_new_unsigned(writer, "comments", book->n_comments);
    dump_new_unsigned(writer, "changes", book->n_changes);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_end(writer);
}
