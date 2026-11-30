#include <string.h>

#include "systems/club/bank/payreq/src/payreq_internal.h"

static void count_refused(payreq_texts_t *texts) {
    if (texts->n_refused < UINT32_MAX) texts->n_refused++;
}

static payreq_text_t *text_at(payreq_texts_t *texts, uint32_t request) {
    if (request == 0 || request > PAYREQ_CAP) return NULL;
    return &texts->texts[request - 1u];
}

static const payreq_text_t *text_of(const payreq_texts_t *texts, uint32_t request) {
    if (texts == NULL || request == 0 || request > PAYREQ_CAP) return NULL;
    return &texts->texts[request - 1u];
}

static void texts_added(payreq_texts_t *texts, const ev_t *event) {
    payreq_request_t request;
    payreq_text_t *text;
    if (!ev_get(event, payreq_row(PAYREQ_ADDED), &request, sizeof request)) {
        count_refused(texts);
        return;
    }
    text = text_at(texts, request.request);
    if (text == NULL || request.reason_len == 0 || request.reason_len > PAYREQ_REASON_MAX) {
        count_refused(texts);
        return;
    }
    if (text->reason_len == request.reason_len) return;
    if (text->reason_len != 0) {
        count_refused(texts);
        return;
    }
    memset(text, 0, sizeof *text);
    text->reason_len = request.reason_len;
}

static bool already_applied(const payreq_text_t *text, const textparts_part_t *part) {
    const textparts_state_t *state = &text->state;
    if (state->n_parts != part->n_parts || state->next_part != part->part + 1u) return false;
    if (state->len < part->len || state->len > PAYREQ_REASON_MAX) return false;
    return memcmp(text->reason + state->len - part->len, part->text, part->len) == 0;
}

static void texts_reason_set(payreq_texts_t *texts, const ev_t *event) {
    textparts_part_t part;
    payreq_text_t *text;
    uint32_t request;
    if (!ev_get(event, payreq_row(PAYREQ_REASON_SET), &part, sizeof part) || part.field != PAYREQ_FIELD_REASON ||
        !payreq_owner_request(&part, &request)) {
        count_refused(texts);
        return;
    }
    text = text_at(texts, request);
    if (text == NULL || text->reason_len == 0) {
        count_refused(texts);
        return;
    }
    if (already_applied(text, &part)) return;
    if (textparts_apply(&text->state, text->reason, PAYREQ_REASON_MAX, &part) == TEXTPARTS_REFUSED) {
        count_refused(texts);
    }
}

void payreq_texts_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case PAYREQ_ADDED: texts_added(slice, event); break;
    case PAYREQ_REASON_SET: texts_reason_set(slice, event); break;
    default: break;
    }
}

core_str_t payreq_reason(const payreq_texts_t *texts, uint32_t request) {
    const payreq_text_t *text = text_of(texts, request);
    core_str_t empty = {NULL, 0};
    if (text == NULL || text->state.len > PAYREQ_REASON_MAX) return empty;
    return textparts_text(&text->state, text->reason);
}

bool payreq_reason_complete(const payreq_texts_t *texts, uint32_t request) {
    const payreq_text_t *text = text_of(texts, request);
    return text != NULL && text->state.len <= PAYREQ_REASON_MAX && textparts_complete(&text->state);
}
