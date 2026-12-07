#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/tests/requests_model_internal.h"

static model_problem problem_of(uint8_t reason, uint8_t field) {
    model_problem problem = {reason, field};
    return problem;
}

static model_problem text_problem(const unsigned char *bytes, uint32_t count, uint8_t field) {
    bool breaks = field == FEEDBACK_FIELD_BODY || field == FEEDBACK_FIELD_COMMENT;
    return requests_model_text_ok(bytes, count, breaks) ? problem_of(0, 0) : problem_of(FEEDBACK_REJECT_BAD_TEXT, field);
}

static bool all_zero(const uint8_t *bytes, uint32_t count) {
    for (uint32_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

static model_problem open_shape(const model_ask *ask, const feedback_open *event) {
    if (ask->seconds <= 0 || !all_zero(event->reserved, sizeof event->reserved) ||
        ask->tail_bytes != (uint32_t)event->title_bytes + event->body_bytes) {
        return problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    }
    if (ask->call->ticket.person == 0) return problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (event->kind < 1 || event->kind > 2) return problem_of(FEEDBACK_REJECT_BAD_KIND, 0);
    if (event->title_bytes == 0 || event->title_bytes > 160 || event->body_bytes > 4096) {
        return problem_of(FEEDBACK_REJECT_BAD_LENGTH, 0);
    }
    return problem_of(0, 0);
}

model_problem model_open_problem(const model_ask *ask, const feedback_open *event) {
    const model_state *model = ask->model;
    model_problem problem = open_shape(ask, event);
    if (problem.reason != 0) return problem;
    if (model->n_requests >= FEEDBACK_CAP) return problem_of(FEEDBACK_REJECT_FULL, 0);
    problem = text_problem(ask->tail, event->title_bytes, FEEDBACK_FIELD_TITLE);
    if (problem.reason != 0) return problem;
    problem = text_problem(ask->tail + event->title_bytes, event->body_bytes, FEEDBACK_FIELD_BODY);
    if (problem.reason != 0) return problem;
    return model_fits(model->body_used, 0, event->body_bytes, REQUESTS_BODY_POOL_BYTES) ? problem_of(0, 0)
                                                                                         : problem_of(FEEDBACK_REJECT_FULL, 0);
}

static bool edit_malformed(const model_ask *ask, const feedback_edit *event) {
    if (ask->seconds <= 0 || !all_zero(event->reserved, sizeof event->reserved)) return true;
    if (ask->tail_bytes != (uint32_t)event->title_bytes + event->body_bytes) return true;
    if (event->edits == 0 || (event->edits & ~3u) != 0) return true;
    return (event->title_bytes != 0 && (event->edits & 1u) == 0) || (event->body_bytes != 0 && (event->edits & 2u) == 0);
}

static model_problem edit_content(const model_ask *ask, const feedback_edit *event) {
    model_problem problem = problem_of(0, 0);
    if (((event->edits & 1u) != 0 && (event->title_bytes == 0 || event->title_bytes > 160)) || event->body_bytes > 4096) {
        return problem_of(FEEDBACK_REJECT_BAD_LENGTH, 0);
    }
    if (ask->model->n_changes >= FEEDBACK_CHANGES_CAP) return problem_of(FEEDBACK_REJECT_CHANGES_FULL, 0);
    if ((event->edits & 1u) != 0) problem = text_problem(ask->tail, event->title_bytes, FEEDBACK_FIELD_TITLE);
    if (problem.reason == 0 && (event->edits & 2u) != 0) {
        problem = text_problem(ask->tail + event->title_bytes, event->body_bytes, FEEDBACK_FIELD_BODY);
    }
    return problem;
}

static model_problem edit_state(const model_ask *ask, const model_request *entry) {
    if (ask->call->ticket.person == 0) return problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (entry == NULL) return problem_of(FEEDBACK_REJECT_UNKNOWN, 0);
    if (ask->call->ticket.person != entry->author) return problem_of(FEEDBACK_REJECT_NOT_AUTHOR, 0);
    if (!model_is_open(entry->status)) return problem_of(FEEDBACK_REJECT_CLOSED, 0);
    return problem_of(0, 0);
}

model_problem model_edit_problem(const model_ask *ask, const feedback_edit *event) {
    const model_request *entry = model_find(ask->model, event->request);
    model_problem problem;
    if (edit_malformed(ask, event)) return problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    problem = edit_state(ask, entry);
    if (problem.reason == 0) problem = edit_content(ask, event);
    if (problem.reason != 0) return problem;
    if ((event->edits & 2u) != 0 && !model_fits(ask->model->body_used, entry->body_len, event->body_bytes,
                                                 REQUESTS_BODY_POOL_BYTES)) {
        return problem_of(FEEDBACK_REJECT_CHANGES_FULL, 0);
    }
    return problem;
}

static uint8_t withdrawal_reason(const model_ask *ask, const model_request *entry, const feedback_set_status *event) {
    bool author = ask->call->ticket.person == entry->author;
    if (entry->status == 8 && !author) return FEEDBACK_REJECT_WITHDRAWN;
    if (event->status != 8) return 0;
    if (!author) return FEEDBACK_REJECT_NOT_AUTHOR;
    return model_is_open(entry->status) ? 0 : FEEDBACK_REJECT_CLOSED;
}

static bool bad_duplicate(const model_ask *ask, const feedback_set_status *event) {
    const model_request *original = model_find(ask->model, event->duplicate_of);
    if (event->status != 7) return false;
    return original == NULL || event->duplicate_of == event->request || original->status == 7;
}

static model_problem status_state(const model_ask *ask, const model_request *entry, const feedback_set_status *event) {
    model_problem problem = text_problem(ask->tail, event->note_bytes, FEEDBACK_FIELD_NONE);
    uint8_t reason;
    if (event->status == 0 || event->status > 8) return problem_of(FEEDBACK_REJECT_BAD_STATUS, 0);
    if (problem.reason != 0) return problem;
    if (event->status == entry->status && (event->status != 7 || event->duplicate_of == entry->duplicate_of)) {
        return problem_of(FEEDBACK_REJECT_SAME_STATUS, 0);
    }
    reason = withdrawal_reason(ask, entry, event);
    if (reason != 0) return problem_of(reason, 0);
    if (bad_duplicate(ask, event)) return problem_of(FEEDBACK_REJECT_BAD_DUPLICATE, 0);
    return ask->model->n_changes >= FEEDBACK_CHANGES_CAP ? problem_of(FEEDBACK_REJECT_CHANGES_FULL, 0) : problem_of(0, 0);
}

model_problem model_status_problem(const model_ask *ask, const feedback_set_status *event) {
    const model_request *entry = model_find(ask->model, event->request);
    if (ask->seconds <= 0 || !all_zero(event->reserved, sizeof event->reserved) || ask->tail_bytes != event->note_bytes ||
        event->note_bytes > 48 || (event->duplicate_of != 0 && event->status != 7)) {
        return problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    }
    if (ask->call->ticket.person == 0) return problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (entry == NULL) return problem_of(FEEDBACK_REJECT_UNKNOWN, 0);
    return status_state(ask, entry, event);
}

static model_problem comment_shape(const model_ask *ask, const feedback_comment *event) {
    if (ask->seconds <= 0 || event->reserved != 0 || ask->tail_bytes != event->text_bytes) {
        return problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    }
    if (ask->call->ticket.person == 0) return problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (model_find(ask->model, event->request) == NULL) return problem_of(FEEDBACK_REJECT_UNKNOWN, 0);
    if (event->text_bytes == 0 || event->text_bytes > 1024) return problem_of(FEEDBACK_REJECT_BAD_LENGTH, 0);
    return problem_of(0, 0);
}

model_problem model_comment_problem(const model_ask *ask, const feedback_comment *event) {
    const model_state *model = ask->model;
    model_problem problem = comment_shape(ask, event);
    if (problem.reason != 0) return problem;
    if (model->n_comments >= FEEDBACK_COMMENTS_CAP) return problem_of(FEEDBACK_REJECT_COMMENTS_FULL, 0);
    problem = text_problem(ask->tail, event->text_bytes, FEEDBACK_FIELD_COMMENT);
    if (problem.reason != 0) return problem;
    if (!model_fits(model->comment_used, 0, event->text_bytes, REQUESTS_COMMENT_POOL_BYTES)) {
        return problem_of(FEEDBACK_REJECT_COMMENTS_FULL, 0);
    }
    return problem;
}
