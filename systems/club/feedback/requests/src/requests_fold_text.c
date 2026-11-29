#include <string.h>

#include "systems/club/feedback/requests/src/requests_internal.h"

static requests_body_t *body_of(requests_bodies_t *b, uint32_t id) {
    if (id == 0 || id > REQUESTS_CAP) return NULL;
    return &b->body[id - 1u];
}

static bool body_is_untouched(const requests_body_t *x) {
    return x->len == 0 && requests_all_zero(&x->state, sizeof x->state);
}

static void reset_body(requests_body_t *x, uint16_t len) {
    memset(x, 0, sizeof *x);
    x->len = len;
}

static void fold_body_opened(requests_bodies_t *b, const ev_t *e) {
    requests_open_t o;
    requests_body_t *x;
    if (!ev_get(e, requests_row(REQUESTS_OPENED), &o, sizeof o)) return;
    x = body_of(b, o.id);
    if (x == NULL || !body_is_untouched(x)) return;
    reset_body(x, o.body_len);
}

static void fold_body_part(requests_bodies_t *b, const ev_t *e) {
    textparts_part_t p;
    requests_body_t *x;
    uint32_t id;
    if (!ev_get(e, requests_row(REQUESTS_BODY_PART), &p, sizeof p)) return;
    if (p.field != REQUESTS_FIELD_BODY || !club_id_to_u32(p.owner, &id)) return;
    x = body_of(b, id);
    if (x == NULL) return;
    (void)textparts_apply(&x->state, x->text, requests_room(x->len, sizeof x->text), &p);
}

static void fold_body_edited(requests_bodies_t *b, const ev_t *e) {
    requests_edit_t d;
    requests_body_t *x;
    if (!ev_get(e, requests_row(REQUESTS_EDITED), &d, sizeof d)) return;
    if ((d.edits & REQUESTS_EDITS_BODY) == 0) return;
    x = body_of(b, d.request);
    if (x == NULL) return;
    reset_body(x, d.body_len);
}

void requests_fold_bodies(void *slice, const ev_t *e) {
    if (slice == NULL || e == NULL) return;
    switch (e->h.type) {
    case REQUESTS_OPENED: fold_body_opened(slice, e); break;
    case REQUESTS_BODY_PART: fold_body_part(slice, e); break;
    case REQUESTS_EDITED: fold_body_edited(slice, e); break;
    default: break;
    }
}

static void fold_commented(requests_comments_t *c, const ev_t *e) {
    requests_comment_t m;
    requests_comment_entry_t *x;
    if (!ev_get(e, requests_row(REQUESTS_COMMENTED), &m, sizeof m)) return;
    if (c->n_comments >= REQUESTS_COMMENTS_CAP || m.id != c->n_comments + 1u) return;
    x = &c->comment[c->n_comments];
    memset(x, 0, sizeof *x);
    x->at = m.at;
    x->request = m.request;
    x->author = m.author;
    x->len = m.len;
    c->n_comments++;
}

static void fold_comment_part(requests_comments_t *c, const ev_t *e) {
    textparts_part_t p;
    requests_comment_entry_t *x;
    uint32_t id;
    if (!ev_get(e, requests_row(REQUESTS_COMMENT_PART), &p, sizeof p)) return;
    if (p.field != REQUESTS_FIELD_COMMENT || !club_id_to_u32(p.owner, &id)) return;
    if (id == 0 || id > c->n_comments || id > REQUESTS_COMMENTS_CAP) return;
    x = &c->comment[id - 1u];
    (void)textparts_apply(&x->state, x->text, requests_room(x->len, sizeof x->text), &p);
}

void requests_fold_comments(void *slice, const ev_t *e) {
    if (slice == NULL || e == NULL) return;
    switch (e->h.type) {
    case REQUESTS_COMMENTED: fold_commented(slice, e); break;
    case REQUESTS_COMMENT_PART: fold_comment_part(slice, e); break;
    default: break;
    }
}

static requests_change_t *next_change(requests_history_t *h) {
    requests_change_t *x;
    if (h->n_changes >= REQUESTS_CHANGES_CAP) return NULL;
    x = &h->change[h->n_changes++];
    memset(x, 0, sizeof *x);
    return x;
}

static void fold_status_change(requests_history_t *h, const ev_t *e) {
    requests_status_t c;
    requests_change_t *x;
    if (!ev_get(e, requests_row(REQUESTS_STATUS_SET), &c, sizeof c)) return;
    x = next_change(h);
    if (x == NULL) return;
    x->at = c.at;
    x->request = c.request;
    x->by = c.by;
    x->duplicate_of = c.duplicate_of;
    x->status = c.status;
    x->from = c.from;
    x->note_len = c.note_len;
    memcpy(x->note, c.note, requests_room(c.note_len, sizeof x->note));
}

static void fold_edit_change(requests_history_t *h, const ev_t *e) {
    requests_edit_t d;
    requests_change_t *x;
    if (!ev_get(e, requests_row(REQUESTS_EDITED), &d, sizeof d)) return;
    x = next_change(h);
    if (x == NULL) return;
    x->at = d.at;
    x->request = d.request;
    x->by = d.by;
    x->edits = d.edits;
}

void requests_fold_history(void *slice, const ev_t *e) {
    if (slice == NULL || e == NULL) return;
    switch (e->h.type) {
    case REQUESTS_STATUS_SET: fold_status_change(slice, e); break;
    case REQUESTS_EDITED: fold_edit_change(slice, e); break;
    default: break;
    }
}
