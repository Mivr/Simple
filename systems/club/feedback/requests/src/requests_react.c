#include "systems/club/feedback/requests/src/requests_internal.h"

enum { EDITS_KNOWN = REQUESTS_EDITS_TITLE | REQUESTS_EDITS_BODY };

static uint8_t open_problem(const requests_slice_t *s, const requests_open_t *o) {
    if (o->id != 0 || !requests_all_zero(o->reserved, sizeof o->reserved) || o->at <= 0) {
        return REQUESTS_REJECT_MALFORMED;
    }
    if (o->author == 0) return REQUESTS_REJECT_NOBODY;
    if (o->kind != REQUESTS_FEATURE && o->kind != REQUESTS_BUG) return REQUESTS_REJECT_BAD_KIND;
    if (o->title_len == 0 || o->title_len > REQUESTS_TITLE_MAX || o->body_len > REQUESTS_BODY_MAX) {
        return REQUESTS_REJECT_BAD_LENGTH;
    }
    if (s->n_requests >= REQUESTS_CAP) return REQUESTS_REJECT_FULL;
    return REQUESTS_FINE;
}

static void react_open(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out) {
    requests_open_t o;
    uint8_t problem;
    if (!ev_get(cmd, requests_row(REQUESTS_OPEN), &o, sizeof o)) return;
    problem = open_problem(v->list, &o);
    if (problem != REQUESTS_FINE) {
        requests_refuse(out, cmd, 0, problem, 0);
        return;
    }
    o.id = v->list->n_requests + 1u;
    requests_reply(out, cmd, REQUESTS_OPENED, &o, sizeof o);
}

static bool edit_is_malformed(const requests_edit_t *d) {
    bool title = (d->edits & REQUESTS_EDITS_TITLE) != 0;
    bool body = (d->edits & REQUESTS_EDITS_BODY) != 0;
    if (d->at <= 0 || !requests_all_zero(d->reserved, sizeof d->reserved)) return true;
    if (d->edits == 0 || (d->edits & ~EDITS_KNOWN) != 0) return true;
    return (d->title_len != 0 && !title) || (d->body_len != 0 && !body);
}

static bool edit_has_bad_length(const requests_edit_t *d) {
    bool title = (d->edits & REQUESTS_EDITS_TITLE) != 0;
    if (title && (d->title_len == 0 || d->title_len > REQUESTS_TITLE_MAX)) return true;
    return d->body_len > REQUESTS_BODY_MAX;
}

static uint8_t edit_problem(const requests_view_t *v, const requests_edit_t *d) {
    const requests_entry_t *r = requests_get(v->list, d->request);
    if (edit_is_malformed(d)) return REQUESTS_REJECT_MALFORMED;
    if (d->by == 0) return REQUESTS_REJECT_NOBODY;
    if (r == NULL) return REQUESTS_REJECT_UNKNOWN;
    if (d->by != r->author) return REQUESTS_REJECT_NOT_AUTHOR;
    if (!requests_is_open(r->status)) return REQUESTS_REJECT_CLOSED;
    if (edit_has_bad_length(d)) return REQUESTS_REJECT_BAD_LENGTH;
    if (v->history->n_changes >= REQUESTS_CHANGES_CAP) return REQUESTS_REJECT_CHANGES_FULL;
    return REQUESTS_FINE;
}

static void react_edit(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out) {
    requests_edit_t d;
    uint8_t problem;
    if (!ev_get(cmd, requests_row(REQUESTS_EDIT), &d, sizeof d)) return;
    problem = edit_problem(v, &d);
    if (problem != REQUESTS_FINE) {
        requests_refuse(out, cmd, d.request, problem, 0);
        return;
    }
    requests_reply(out, cmd, REQUESTS_EDITED, &d, sizeof d);
}

static uint8_t comment_problem(const requests_view_t *v, const requests_comment_t *c) {
    if (c->id != 0 || c->reserved != 0 || c->at <= 0) return REQUESTS_REJECT_MALFORMED;
    if (c->author == 0) return REQUESTS_REJECT_NOBODY;
    if (requests_get(v->list, c->request) == NULL) return REQUESTS_REJECT_UNKNOWN;
    if (c->len == 0 || c->len > REQUESTS_COMMENT_MAX) return REQUESTS_REJECT_BAD_LENGTH;
    if (v->comments->n_comments >= REQUESTS_COMMENTS_CAP) return REQUESTS_REJECT_COMMENTS_FULL;
    return REQUESTS_FINE;
}

static void react_comment(const requests_view_t *v, const ev_t *cmd, rx_emit_t *out) {
    requests_comment_t c;
    uint8_t problem;
    if (!ev_get(cmd, requests_row(REQUESTS_COMMENT), &c, sizeof c)) return;
    problem = comment_problem(v, &c);
    if (problem != REQUESTS_FINE) {
        requests_refuse(out, cmd, c.request, problem, 0);
        return;
    }
    c.id = v->comments->n_comments + 1u;
    requests_reply(out, cmd, REQUESTS_COMMENTED, &c, sizeof c);
}

void requests_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    requests_view_t v;
    if (slices == NULL || e == NULL || out == NULL) return;
    v.list = slices[0];
    v.bodies = slices[1];
    v.comments = slices[2];
    v.history = slices[3];
    if (v.list == NULL || v.bodies == NULL || v.comments == NULL || v.history == NULL) return;
    switch (e->h.type) {
    case REQUESTS_OPEN: react_open(&v, e, out); break;
    case REQUESTS_PUT_TEXT: requests_react_put_text(&v, e, out); break;
    case REQUESTS_EDIT: react_edit(&v, e, out); break;
    case REQUESTS_SET_STATUS: requests_react_set_status(&v, e, out); break;
    case REQUESTS_COMMENT: react_comment(&v, e, out); break;
    default: break;
    }
}
