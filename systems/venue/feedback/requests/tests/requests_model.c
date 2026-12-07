#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/tests/requests_model_internal.h"

static const model_request zero_request;

int64_t requests_model_seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

uint32_t model_known(uint32_t count, uint32_t limit) {
    return count < limit ? count : limit;
}

bool model_fits(uint64_t used, uint64_t freed, uint64_t added, uint64_t capacity) {
    return used <= capacity && freed <= used && used - freed + added <= capacity;
}

bool model_is_open(uint8_t status) {
    return status >= 1 && status <= 4;
}

static const model_request *lookup_zero(const model_state *model, uint32_t request) {
    for (uint32_t place = 0; place < model->n_zero; place++) {
        if (model->zero_id[place] == request) return &model->zero[place];
    }
    return &zero_request;
}

static model_request *touch_zero(model_state *model, uint32_t request) {
    for (uint32_t place = 0; place < model->n_zero; place++) {
        if (model->zero_id[place] == request) return &model->zero[place];
    }
    if (model->n_zero >= MODEL_MAX) return NULL;
    model->zero_id[model->n_zero] = request;
    return &model->zero[model->n_zero++];
}

const model_request *model_find(const model_state *model, uint32_t request) {
    if (request == 0 || request > model_known(model->n_requests, FEEDBACK_CAP)) return NULL;
    if (request > model->base_requests) return &model->request[request - model->base_requests - 1u];
    return lookup_zero(model, request);
}

model_request *model_find_mutable(model_state *model, uint32_t request) {
    if (request == 0 || request > model_known(model->n_requests, FEEDBACK_CAP)) return NULL;
    if (request > model->base_requests) return &model->request[request - model->base_requests - 1u];
    return touch_zero(model, request);
}

void requests_model_reset(model_state *model, const uint32_t counts[3], const uint64_t pools[2]) {
    memset(model, 0, sizeof *model);
    model->base_requests = model->n_requests = counts[0];
    model->base_comments = model->n_comments = counts[1];
    model->base_changes = model->n_changes = counts[2];
    model->body_used = pools[0];
    model->comment_used = pools[1];
}

static void fold_opened(model_state *model, const model_input *input) {
    feedback_opened event;
    model_request *entry;
    memcpy(&event, input->fixed, sizeof event);
    if (model->n_requests >= FEEDBACK_CAP || event.request != model->n_requests + 1u || event.title_bytes > 160 ||
        event.body_bytes > 4096 || input->tail_bytes != (uint32_t)event.title_bytes + event.body_bytes) {
        model->n_unapplied++;
        return;
    }
    entry = &model->request[model->n_requests - model->base_requests];
    entry->created = entry->changed = requests_model_seconds(input->time_us);
    entry->author = entry->changed_by = event.author;
    entry->kind = event.kind;
    entry->status = 1;
    entry->title_len = event.title_bytes;
    memcpy(entry->title, input->tail, event.title_bytes);
    entry->missing = event.missing & 3u;
    if (event.body_bytes > 0 && model_fits(model->body_used, 0, event.body_bytes, REQUESTS_BODY_POOL_BYTES)) {
        memcpy(entry->body, input->tail + event.title_bytes, event.body_bytes);
        entry->body_len = event.body_bytes;
        model->body_used += event.body_bytes;
    } else if (event.body_bytes > 0) {
        entry->missing |= 2u;
    }
    model->n_requests++;
}

static void fold_body(model_state *model, model_request *entry, const feedback_edited *event, const unsigned char *text) {
    uint64_t added = event->body_bytes;
    if (model->body_used > REQUESTS_BODY_POOL_BYTES) {
        entry->body_len = 0;
        entry->missing |= 2u;
        return;
    }
    entry->missing &= (uint8_t)~2u;
    if (!model_fits(model->body_used, entry->body_len, added, REQUESTS_BODY_POOL_BYTES)) {
        added = 0;
        entry->missing |= 2u;
    }
    model->body_used = model->body_used - entry->body_len + added;
    entry->body_len = (uint32_t)added;
    memcpy(entry->body, text, added);
}

static void fold_edited(model_state *model, const model_input *input) {
    feedback_edited event;
    model_request *entry;
    memcpy(&event, input->fixed, sizeof event);
    entry = model_find_mutable(model, event.request);
    if (entry == NULL || event.title_bytes > 160 || event.body_bytes > 4096 ||
        input->tail_bytes != (uint32_t)event.title_bytes + event.body_bytes) {
        model->n_unapplied++;
        return;
    }
    entry->edited = requests_model_seconds(input->time_us);
    if ((event.edits & 1u) != 0) {
        entry->title_len = event.title_bytes;
        memcpy(entry->title, input->tail, event.title_bytes);
        entry->missing = (uint8_t)((entry->missing & 2u) | (event.missing & 1u));
    }
    if ((event.edits & 2u) != 0) fold_body(model, entry, &event, input->tail + event.title_bytes);
    if ((event.edits & 2u) != 0) entry->missing |= event.missing & 2u;
    if (model->n_changes >= FEEDBACK_CHANGES_CAP) return;
    model->change[model->n_changes++ - model->base_changes] =
        (model_change){.time = entry->edited, .request = event.request, .person = event.editor, .edits = event.edits & 3u};
}

static void fold_status_set(model_state *model, const model_input *input) {
    feedback_status_set event;
    model_request *entry;
    model_change *change;
    memcpy(&event, input->fixed, sizeof event);
    entry = model_find_mutable(model, event.request);
    if (entry == NULL || event.status < 1 || event.status > 8 || event.from_status < 1 || event.from_status > 8 ||
        event.note_bytes > 48 || input->tail_bytes != event.note_bytes) {
        model->n_unapplied++;
        return;
    }
    entry->prev_status = event.from_status;
    entry->status = event.status;
    entry->changed = requests_model_seconds(input->time_us);
    entry->changed_by = event.changer;
    entry->duplicate_of = event.duplicate_of;
    if (model->n_changes >= FEEDBACK_CHANGES_CAP) return;
    change = &model->change[model->n_changes++ - model->base_changes];
    *change = (model_change){.time = entry->changed, .request = event.request, .person = event.changer,
                             .duplicate_of = event.duplicate_of, .status = event.status, .from = event.from_status,
                             .note_len = (uint8_t)event.note_bytes};
    memcpy(change->note, input->tail, event.note_bytes);
}

static void fold_commented(model_state *model, const model_input *input) {
    feedback_commented event;
    model_request *entry;
    model_comment *comment;
    memcpy(&event, input->fixed, sizeof event);
    entry = model_find_mutable(model, event.request);
    if (entry == NULL || model->n_comments >= FEEDBACK_COMMENTS_CAP || event.comment != model->n_comments + 1u ||
        event.text_bytes > 1024 || input->tail_bytes != event.text_bytes) {
        model->n_unapplied++;
        return;
    }
    comment = &model->comment[model->n_comments++ - model->base_comments];
    *comment = (model_comment){.created = requests_model_seconds(input->time_us), .request = event.request, .author = event.author,
                               .missing = event.missing & 1u};
    if (event.text_bytes > 0 && model_fits(model->comment_used, 0, event.text_bytes, REQUESTS_COMMENT_POOL_BYTES)) {
        memcpy(comment->text, input->tail, event.text_bytes);
        comment->len = event.text_bytes;
        model->comment_used += event.text_bytes;
    } else if (event.text_bytes > 0) {
        comment->missing = 1;
    }
    if (entry->n_comments < UINT16_MAX) entry->n_comments++;
    entry->commented = comment->created;
}

void requests_model_fold(model_state *model, const model_input *input) {
    if (input->kind == FEEDBACK_OPENED) fold_opened(model, input);
    if (input->kind == FEEDBACK_EDITED) fold_edited(model, input);
    if (input->kind == FEEDBACK_STATUS_SET) fold_status_set(model, input);
    if (input->kind == FEEDBACK_COMMENTED) fold_commented(model, input);
    if (input->kind == FEEDBACK_REJECTED && model->n_rejected < UINT32_MAX) model->n_rejected++;
}
