#include <string.h>

#include "systems/club/feedback/requests/src/requests_internal.h"

static requests_entry_t *known_entry(requests_slice_t *s, uint32_t id) {
    if (id == 0 || id > requests_known_count(s)) return NULL;
    return &s->req[id - 1u];
}

static void fold_opened(requests_slice_t *s, const ev_t *e) {
    requests_open_t o;
    requests_entry_t *x;
    if (!ev_get(e, requests_row(REQUESTS_OPENED), &o, sizeof o)) return;
    if (s->n_requests >= REQUESTS_CAP || o.id != s->n_requests + 1u) return;
    x = &s->req[s->n_requests];
    memset(x, 0, sizeof *x);
    x->created_utc = o.at;
    x->changed_utc = o.at;
    x->author = o.author;
    x->changed_by = o.author;
    x->kind = o.kind;
    x->status = REQUESTS_STATUS_NEW;
    x->title_len = o.title_len;
    s->n_requests++;
}

static void fold_title_part(requests_slice_t *s, const ev_t *e) {
    textparts_part_t p;
    requests_entry_t *x;
    uint32_t id;
    if (!ev_get(e, requests_row(REQUESTS_TITLE_PART), &p, sizeof p)) return;
    if (p.field != REQUESTS_FIELD_TITLE || !club_id_to_u32(p.owner, &id)) return;
    x = known_entry(s, id);
    if (x == NULL) return;
    (void)textparts_apply(&x->title_state, x->title, requests_room(x->title_len, sizeof x->title), &p);
}

static void fold_edited(requests_slice_t *s, const ev_t *e) {
    requests_edit_t d;
    requests_entry_t *x;
    if (!ev_get(e, requests_row(REQUESTS_EDITED), &d, sizeof d)) return;
    x = known_entry(s, d.request);
    if (x == NULL) return;
    x->edited_utc = d.at;
    if ((d.edits & REQUESTS_EDITS_TITLE) == 0) return;
    x->title_len = d.title_len;
    memset(&x->title_state, 0, sizeof x->title_state);
    memset(x->title, 0, sizeof x->title);
}

static void fold_status_set(requests_slice_t *s, const ev_t *e) {
    requests_status_t c;
    requests_entry_t *x;
    if (!ev_get(e, requests_row(REQUESTS_STATUS_SET), &c, sizeof c)) return;
    x = known_entry(s, c.request);
    if (x == NULL) return;
    x->prev_status = c.from;
    x->status = c.status;
    x->changed_utc = c.at;
    x->changed_by = c.by;
    x->duplicate_of = c.duplicate_of;
}

static uint32_t comments_counted(const requests_slice_t *s) {
    uint32_t n = requests_known_count(s), i, sum = 0;
    for (i = 0; i < n; i++) sum += s->req[i].n_comments;
    return sum;
}

static void fold_commented(requests_slice_t *s, const ev_t *e) {
    requests_comment_t c;
    requests_entry_t *x;
    if (!ev_get(e, requests_row(REQUESTS_COMMENTED), &c, sizeof c)) return;
    x = known_entry(s, c.request);
    if (x == NULL || c.id > REQUESTS_COMMENTS_CAP || c.id != comments_counted(s) + 1u) return;
    if (x->n_comments < UINT16_MAX) x->n_comments++;
    x->commented_utc = c.at;
}

static void fold_rejected(requests_slice_t *s, const ev_t *e) {
    requests_rejected_t r;
    if (!ev_get(e, requests_row(REQUESTS_REJECTED), &r, sizeof r)) return;
    if (s->n_rejected < UINT32_MAX) s->n_rejected++;
}

void requests_fold_list(void *slice, const ev_t *e) {
    if (slice == NULL || e == NULL) return;
    switch (e->h.type) {
    case REQUESTS_OPENED: fold_opened(slice, e); break;
    case REQUESTS_TITLE_PART: fold_title_part(slice, e); break;
    case REQUESTS_EDITED: fold_edited(slice, e); break;
    case REQUESTS_STATUS_SET: fold_status_set(slice, e); break;
    case REQUESTS_COMMENTED: fold_commented(slice, e); break;
    case REQUESTS_REJECTED: fold_rejected(slice, e); break;
    default: break;
    }
}
