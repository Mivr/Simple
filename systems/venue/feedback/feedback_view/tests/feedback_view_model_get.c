#include <string.h>

#include "systems/venue/feedback/feedback_view/tests/feedback_view_model.h"

typedef struct model_window {
    const requests_comment_entry *entry[MODEL_PAGE];
    size_t count;
} model_window;

static size_t comments_known(const model_case *current) {
    const requests_book *book = current->book;
    return book->n_comments < FEEDBACK_COMMENTS_CAP ? book->n_comments : FEEDBACK_COMMENTS_CAP;
}

static size_t changes_known(const model_case *current) {
    const requests_book *book = current->book;
    return book->n_changes < FEEDBACK_CHANGES_CAP ? book->n_changes : FEEDBACK_CHANGES_CAP;
}

uint32_t model_comment_total(const model_case *current, uint32_t request) {
    uint32_t total = 0;
    for (size_t place = 0; place < comments_known(current); place++) {
        if (current->book->comment[place].request == request) total++;
    }
    return total;
}

static void put_title_status(const model_case *current, model_text *out, uint32_t request, const requests_entry *entry) {
    const requests_entry *original = feedback_view_model_find(current, entry->duplicate_of);
    model_put_id(out, request);
    model_put_text(out, entry->kind == FEEDBACK_KIND_BUG ? " bug: " : " feature: ");
    if (model_title_whole(entry)) feedback_view_model_put(out, entry->title, entry->title_len);
    else model_put_text(out, "(title not fully received)");
    model_put_text(out, "\nStatus: ");
    model_put_status(out, entry);
    if (entry->status == FEEDBACK_STATUS_DUPLICATE && original != NULL) {
        model_put_text(out, " (now ");
        model_put_status(out, original);
        model_put_text(out, ")");
    }
    model_put_text(out, " since ");
    feedback_view_model_put_time(out, entry->changed_utc);
    model_put_text(out, ", set by ");
    model_put_name(current, out, entry->changed_by);
    model_put_text(out, "\n");
}

static void put_author(const model_case *current, model_text *out, const requests_entry *entry) {
    model_put_text(out, "Author: ");
    model_put_name(current, out, entry->author);
    model_put_text(out, ", created ");
    feedback_view_model_put_time(out, entry->created_utc);
    if (entry->edited_utc != 0) {
        model_put_text(out, ", last edited ");
        feedback_view_model_put_time(out, entry->edited_utc);
    }
    model_put_text(out, "\n");
}

static void put_incomplete(const model_case *current, model_text *out, const requests_entry *entry) {
    bool title = model_title_whole(entry);
    bool body = model_body_whole(current->book, entry);
    if (title && body) return;
    if (!title && !body) model_put_text(out, "INCOMPLETE: the title and the body were not fully received; the author can send them again");
    else if (title) model_put_text(out, "INCOMPLETE: the body was not fully received; the author can send it again");
    else model_put_text(out, "INCOMPLETE: the title was not fully received; the author can send it again");
    model_put_text(out, " with edit_request.\n");
}

static void put_body(const model_case *current, model_text *out, const requests_entry *entry) {
    if (!model_body_whole(current->book, entry)) {
        model_put_text(out, "Body: not fully received\n");
    } else if (entry->body_len == 0) {
        model_put_text(out, "Body: none\n");
    } else {
        model_put_text(out, "Body:\n  ");
        model_put_indented(out, current->book->body_pool + entry->body_at, entry->body_len);
        model_put_text(out, "\n");
    }
}

static void put_change(const model_case *current, model_text *out, const requests_entry *entry, const requests_change *change) {
    size_t note = change->note_len < FEEDBACK_NOTE_MAX ? change->note_len : FEEDBACK_NOTE_MAX;
    model_put_text(out, "- ");
    feedback_view_model_put_time(out, change->time_utc);
    model_put_text(out, " ");
    model_put_name(current, out, change->person);
    model_put_text(out, ": ");
    if (change->edits != 0) {
        model_put_text(out, change->edits == FEEDBACK_EDITS_ALL ? "edited the title and the body"
                            : change->edits == FEEDBACK_EDITS_TITLE ? "edited the title" : "edited the body");
        model_put_text(out, "\n");
        return;
    }
    model_put_text(out, model_status_name(entry->kind, change->from_status));
    model_put_text(out, " -> ");
    model_put_text(out, model_status_name(entry->kind, change->status));
    if (change->status == FEEDBACK_STATUS_DUPLICATE && change->duplicate_of != 0) {
        model_put_text(out, " of ");
        model_put_id(out, change->duplicate_of);
    }
    if (note > 0) model_put_text(out, "; note: ");
    feedback_view_model_put(out, change->note, note);
    model_put_text(out, "\n");
}

static void put_history(const model_case *current, model_text *out, uint32_t request, const requests_entry *entry) {
    size_t total = 0;
    size_t skip;
    size_t seen = 0;
    for (size_t place = 0; place < changes_known(current); place++) total += current->book->change[place].request == request;
    skip = total > MODEL_PAGE ? total - MODEL_PAGE : 0;
    model_put_text(out, "History (");
    feedback_view_model_put_number(out, total + 1u);
    model_put_text(out, "):\n- ");
    feedback_view_model_put_time(out, entry->created_utc);
    model_put_text(out, " ");
    model_put_name(current, out, entry->author);
    model_put_text(out, ": created as ");
    model_put_text(out, model_status_name(entry->kind, FEEDBACK_STATUS_NEW));
    model_put_text(out, "\n");
    if (skip > 0) {
        model_put_text(out, "- (");
        model_put_counted(out, skip, "earlier change", "earlier changes");
        model_put_text(out, " not shown)\n");
    }
    for (size_t place = 0; place < changes_known(current); place++) {
        if (current->book->change[place].request != request || seen++ < skip) continue;
        put_change(current, out, entry, &current->book->change[place]);
    }
}

static void comment_text(const model_case *current, const requests_comment_entry *comment, const char **bytes, size_t *length) {
    uint64_t end = (uint64_t)comment->text_at + comment->text_len;
    *bytes = NULL;
    *length = 0;
    if (comment->text_len == 0 || comment->missing != 0) return;
    if (comment->text_len > FEEDBACK_COMMENT_MAX || end > current->book->comment_used) return;
    *bytes = current->book->comment_pool + comment->text_at;
    *length = comment->text_len;
}

static size_t comment_bytes(const model_case *current, const requests_comment_entry *comment) {
    const char *bytes;
    size_t length;
    bool whole = comment->text_len > 0 && comment->missing == 0;
    comment_text(current, comment, &bytes, &length);
    return 2 + 16 + 1 + model_name_bytes(current, comment->author) + 2 + (whole ? model_indented_bytes(bytes, length) : 33) + 1;
}

static void put_comment(const model_case *current, model_text *out, const requests_comment_entry *comment) {
    const char *bytes;
    size_t length;
    bool whole = comment->text_len > 0 && comment->missing == 0;
    comment_text(current, comment, &bytes, &length);
    model_put_text(out, "- ");
    feedback_view_model_put_time(out, comment->created_utc);
    model_put_text(out, " ");
    model_put_name(current, out, comment->author);
    model_put_text(out, ": ");
    if (whole) model_put_indented(out, bytes, length);
    else model_put_text(out, "(comment text not fully received)");
    model_put_text(out, "\n");
}

static size_t gather(const model_case *current, uint32_t request, size_t lowest, model_window *window) {
    size_t number = 0;
    window->count = 0;
    for (size_t place = 0; place < comments_known(current); place++) {
        if (current->book->comment[place].request != request) continue;
        number++;
        if (number >= lowest && window->count < MODEL_PAGE) window->entry[window->count++] = &current->book->comment[place];
    }
    return window->count;
}

static size_t fitting(const model_case *current, const model_text *out, const model_window *window) {
    size_t used = out->length + MODEL_RESERVE;
    size_t room = used < MODEL_BUDGET ? MODEL_BUDGET - used : 0;
    size_t taken = 0;
    size_t fit = 0;
    while (fit < window->count) {
        size_t bytes = comment_bytes(current, window->entry[window->count - 1 - fit]);
        if (taken > 0 && taken + bytes > room) break;
        taken += bytes;
        fit++;
    }
    return fit;
}

static void put_comments(const model_case *current, model_text *out, uint32_t request) {
    size_t total = model_comment_total(current, request);
    size_t newest = current->answered->position;
    size_t lowest;
    size_t fit;
    model_window window;
    if (total == 0) {
        model_put_text(out, "Comments: none\n");
        return;
    }
    if (newest == 0 || newest > total) newest = total;
    lowest = newest > MODEL_PAGE ? newest - MODEL_PAGE + 1 : 1;
    (void)gather(current, request, lowest, &window);
    if (window.count > newest - lowest + 1) window.count = newest - lowest + 1;
    fit = fitting(current, out, &window);
    model_put_text(out, "Comments ");
    feedback_view_model_put_number(out, newest + 1 - fit);
    model_put_text(out, "-");
    feedback_view_model_put_number(out, newest);
    model_put_text(out, " of ");
    feedback_view_model_put_number(out, total);
    model_put_text(out, ", oldest first:\n");
    for (size_t place = window.count - fit; place < window.count; place++) put_comment(current, out, window.entry[place]);
    if (newest + 1 - fit > 1) {
        model_put_counted(out, newest - fit, "earlier comment", "earlier comments");
        model_put_text(out, " not shown; call get_request with comments_from ");
        feedback_view_model_put_number(out, newest - fit);
        model_put_text(out, newest - fit == 1 ? " to see it.\n" : " to see them.\n");
    }
}

void model_get(const model_case *current, model_text *out) {
    uint32_t request = current->answered->request;
    const requests_entry *entry = feedback_view_model_find(current, request);
    put_title_status(current, out, request, entry);
    put_author(current, out, entry);
    put_incomplete(current, out, entry);
    put_body(current, out, entry);
    put_history(current, out, request, entry);
    put_comments(current, out, request);
}
