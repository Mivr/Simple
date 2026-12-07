#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/tests/requests_model_internal.h"

static bool counters_match(const model_state *model, const requests_book *book) {
    return model->n_requests == book->n_requests && model->n_comments == book->n_comments &&
           model->n_changes == book->n_changes && model->body_used == book->body_used &&
           model->comment_used == book->comment_used && model->n_rejected == book->n_rejected &&
           model->n_unapplied == book->n_unapplied;
}

static bool text_equal(core_str_t text, const char *expected, uint32_t count) {
    return text.len == count && (count == 0 || memcmp(text.ptr, expected, count) == 0);
}

static bool request_times_match(const model_request *want, const requests_entry *have) {
    return want->created == have->created_utc && want->changed == have->changed_utc && want->edited == have->edited_utc &&
           want->commented == have->commented_utc;
}

static bool request_marks_match(const model_request *want, const requests_entry *have) {
    if (want->duplicate_of != have->duplicate_of || want->n_comments != have->n_comments) return false;
    if (want->kind != have->kind || want->status != have->status) return false;
    return want->prev_status == have->prev_status && want->missing == have->missing;
}

static bool request_fields_match(const model_request *want, const requests_entry *have) {
    if (!request_times_match(want, have) || !request_marks_match(want, have)) return false;
    if (want->author != have->author || want->changed_by != have->changed_by) return false;
    return want->title_len == have->title_len && want->body_len == have->body_len;
}

static bool request_texts_match(const model_request *want, const requests_book *book, uint32_t request) {
    bool title_has = (want->missing & 1u) == 0 && want->title_len > 0;
    bool body_has = (want->missing & 2u) == 0 && want->body_len > 0;
    if (!text_equal(requests_title(book, request), want->title, title_has ? want->title_len : 0)) return false;
    if (!text_equal(requests_body(book, request), want->body, body_has ? want->body_len : 0)) return false;
    return requests_title_complete(book, request) == title_has && requests_body_complete(book, request) == ((want->missing & 2u) == 0);
}

static bool request_matches(const model_state *model, const requests_book *book, uint32_t request) {
    const model_request *want = model_find(model, request);
    const requests_entry *have = requests_get(book, request);
    return have != NULL && request_fields_match(want, have) && request_texts_match(want, book, request);
}

static bool requests_match(const model_state *model, const requests_book *book) {
    for (uint64_t request = (uint64_t)model->base_requests + 1u; request <= model->n_requests && request <= FEEDBACK_CAP;
         request++) {
        if (!request_matches(model, book, (uint32_t)request)) return false;
    }
    for (uint32_t place = 0; place < model->n_zero; place++) {
        if (!request_matches(model, book, model->zero_id[place])) return false;
    }
    return true;
}

static bool comment_matches(const model_comment *want, const requests_book *book, const requests_comment_entry *have) {
    bool text_has = want->missing == 0 && want->len > 0;
    if (want->created != have->created_utc || want->request != have->request || want->author != have->author) return false;
    if (want->len != have->text_len || want->missing != have->missing) return false;
    return text_equal(requests_comment_text(book, have), want->text, text_has ? want->len : 0) &&
           requests_comment_complete(have) == text_has;
}

static bool comments_match(const model_state *model, const requests_book *book) {
    for (uint32_t place = 0; place + model->base_comments < model->n_comments && place + model->base_comments < FEEDBACK_COMMENTS_CAP;
         place++) {
        if (!comment_matches(&model->comment[place], book, &book->comment[place + model->base_comments])) return false;
    }
    return true;
}

static bool change_matches(const model_change *want, const requests_change *have) {
    if (want->time != have->time_utc || want->request != have->request || want->person != have->person) return false;
    if (want->duplicate_of != have->duplicate_of || want->status != have->status || want->from != have->from_status) return false;
    return want->edits == have->edits && want->note_len == have->note_len && memcmp(want->note, have->note, want->note_len) == 0;
}

static bool changes_match(const model_state *model, const requests_book *book) {
    for (uint32_t place = 0; place + model->base_changes < model->n_changes && place + model->base_changes < FEEDBACK_CHANGES_CAP;
         place++) {
        if (!change_matches(&model->change[place], &book->change[place + model->base_changes])) return false;
    }
    return true;
}

bool requests_model_matches(const model_state *model, const requests_book *book) {
    return counters_match(model, book) && requests_match(model, book) && comments_match(model, book) &&
           changes_match(model, book);
}
