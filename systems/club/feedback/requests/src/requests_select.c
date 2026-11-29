#include "systems/club/feedback/requests/src/requests_internal.h"

static const core_str_t no_text = {NULL, 0};

bool requests_is_open(uint8_t status) {
    return status >= REQUESTS_STATUS_NEW && status <= REQUESTS_STATUS_IN_PROGRESS;
}

uint32_t requests_count(const requests_slice_t *s) {
    return s == NULL ? 0 : s->n_requests;
}

const requests_entry_t *requests_get(const requests_slice_t *s, uint32_t id) {
    if (s == NULL || id == 0 || id > requests_known_count(s)) return NULL;
    return &s->req[id - 1u];
}

static bool text_is_complete(const textparts_state_t *state, uint16_t declared) {
    return textparts_complete(state) && state->len == declared;
}

bool requests_title_complete(const requests_slice_t *s, uint32_t id) {
    const requests_entry_t *x = requests_get(s, id);
    return x != NULL && x->title_len > 0 && text_is_complete(&x->title_state, x->title_len);
}

core_str_t requests_title(const requests_slice_t *s, uint32_t id) {
    if (!requests_title_complete(s, id)) return no_text;
    return textparts_text(&s->req[id - 1u].title_state, s->req[id - 1u].title);
}

static const requests_body_t *body_of(const requests_bodies_t *b, uint32_t id) {
    if (b == NULL || id == 0 || id > REQUESTS_CAP) return NULL;
    return &b->body[id - 1u];
}

bool requests_body_complete(const requests_bodies_t *b, uint32_t id) {
    const requests_body_t *x = body_of(b, id);
    return x != NULL && (x->len == 0 || text_is_complete(&x->state, x->len));
}

core_str_t requests_body(const requests_bodies_t *b, uint32_t id) {
    const requests_body_t *x = body_of(b, id);
    if (x == NULL || x->len == 0 || !requests_body_complete(b, id)) return no_text;
    return textparts_text(&x->state, x->text);
}

bool requests_comment_complete(const requests_comment_entry_t *c) {
    return c != NULL && c->len > 0 && text_is_complete(&c->state, c->len);
}

core_str_t requests_comment_text(const requests_comment_entry_t *c) {
    if (!requests_comment_complete(c)) return no_text;
    return textparts_text(&c->state, c->text);
}
