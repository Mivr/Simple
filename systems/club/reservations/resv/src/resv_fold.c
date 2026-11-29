#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static void count_dropped(resv_slice_t *s) {
    if (s->n_dropped < UINT32_MAX) s->n_dropped++;
}

static resv_record_t *claim_record(resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    uint32_t at = resv_record_at(s, id);
    if (at != RESV_NO_SLOT) return &s->rec[at];
    at = resv_free_record_at(s);
    if (at == RESV_NO_SLOT) {
        count_dropped(s);
        return NULL;
    }
    memset(&s->rec[at], 0, sizeof s->rec[at]);
    s->rec[at].flags = RESV_REC_USED;
    s->n_records++;
    return &s->rec[at];
}

static resv_record_t *record_of(resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    uint32_t at = resv_record_at(s, id);
    return at == RESV_NO_SLOT ? NULL : &s->rec[at];
}

static void fold_set(resv_slice_t *s, const ev_t *e) {
    resv_core_t c;
    resv_record_t *rec;
    if (!ev_get(e, resv_row(RESV_SET), &c, sizeof c) || resv_all_zero(c.id, sizeof c.id)) return;
    rec = record_of(s, c.id);
    if (rec != NULL && (rec->flags & RESV_REC_SEEN) != 0 && memcmp(&rec->core, &c, sizeof c) == 0) return;
    rec = claim_record(s, c.id);
    if (rec == NULL) return;
    rec->flags = (uint8_t)(RESV_REC_USED | RESV_REC_SEEN | ((rec->flags & RESV_REC_SEEN) != 0 ? 0 : RESV_REC_FRESH));
    rec->core = c;
    if (c.status == RESV_ACTIVE) rec->cancelled_utc = 0;
}

static void fold_cancelled_at(resv_slice_t *s, const ev_t *e) {
    resv_cancelled_t c;
    resv_record_t *rec;
    if (!ev_get(e, resv_row(RESV_CANCELLED_AT), &c, sizeof c)) return;
    rec = record_of(s, c.id);
    if (rec != NULL) rec->cancelled_utc = c.cancelled_utc;
}

static void fold_removed(resv_slice_t *s, const ev_t *e) {
    resv_id_t r;
    resv_record_t *rec;
    if (!ev_get(e, resv_row(RESV_REMOVED), &r, sizeof r)) return;
    rec = record_of(s, r.id);
    if (rec == NULL) return;
    memset(rec, 0, sizeof *rec);
    s->n_records--;
}

static void fold_changed_outside(resv_slice_t *s, const ev_t *e) {
    resv_outside_t o;
    resv_record_t *rec;
    if (!ev_get(e, resv_row(RESV_CHANGED_OUTSIDE), &o, sizeof o)) return;
    rec = record_of(s, o.id);
    if (rec == NULL) return;
    if (rec->outside_utc != o.updated_utc) rec->outside_fields = 0;
    rec->outside_utc = o.updated_utc;
    rec->outside_fields |= o.fields;
}

static void fold_requested(resv_slice_t *s, const ev_t *e) {
    resv_request_t r;
    uint32_t at;
    if (!ev_get(e, resv_row(RESV_REQUESTED), &r, sizeof r) || r.change == 0) return;
    at = resv_change_at(s, r.change);
    if (at == RESV_NO_SLOT) at = resv_free_change_at(s);
    if (at == RESV_NO_SLOT) {
        count_dropped(s);
        return;
    }
    memset(&s->change[at], 0, sizeof s->change[at]);
    s->change[at].request = r;
    s->change[at].state = RESV_CHANGE_WAITING;
    if (r.change > s->last_change) s->last_change = r.change;
}

static void apply_to_mirror(resv_slice_t *s, const resv_request_t *r) {
    resv_record_t *rec = r->kind == RESV_BOOK ? claim_record(s, r->resv) : record_of(s, r->resv);
    if (rec == NULL) return;
    if (r->kind == RESV_BOOK) {
        memset(rec, 0, sizeof *rec);
        rec->flags = RESV_REC_USED;
    }
    resv_apply_request(r, &rec->core, &rec->cancelled_utc);
}

static resv_change_t *waiting_change(resv_slice_t *s, uint16_t type, const ev_t *e, resv_outcome_t *o) {
    uint32_t at;
    if (!ev_get(e, resv_row(type), o, sizeof *o)) return NULL;
    at = resv_change_at(s, o->change);
    if (at == RESV_NO_SLOT || s->change[at].state != RESV_CHANGE_WAITING) return NULL;
    return &s->change[at];
}

static void fold_applied(resv_slice_t *s, const ev_t *e) {
    resv_outcome_t o;
    resv_change_t *c = waiting_change(s, RESV_APPLIED, e, &o);
    if (c == NULL) return;
    c->state = RESV_CHANGE_APPLIED;
    if (o.applies != 0) apply_to_mirror(s, &c->request);
}

static void fold_failed(resv_slice_t *s, const ev_t *e) {
    resv_outcome_t o;
    resv_change_t *c = waiting_change(s, RESV_FAILED, e, &o);
    if (c == NULL) return;
    c->state = RESV_CHANGE_FAILED;
    memcpy(c->reason, o.reason, sizeof c->reason);
}

static void fold_forgotten(resv_slice_t *s, const ev_t *e) {
    resv_change_id_t f;
    uint32_t at;
    if (!ev_get(e, resv_row(RESV_CHANGE_FORGOTTEN), &f, sizeof f)) return;
    at = resv_change_at(s, f.change);
    if (at != RESV_NO_SLOT) memset(&s->change[at], 0, sizeof s->change[at]);
}

static void fold_rejected(resv_slice_t *s, const ev_t *e) {
    resv_rejected_t r;
    if (ev_get(e, resv_row(RESV_REJECTED), &r, sizeof r) && s->n_rejected < UINT32_MAX) s->n_rejected++;
}

void resv_fold(void *slice, const ev_t *e) {
    resv_slice_t *s = slice;
    if (s == NULL || e == NULL) return;
    switch (e->h.type) {
    case RESV_SET: fold_set(s, e); break;
    case RESV_CANCELLED_AT: fold_cancelled_at(s, e); break;
    case RESV_REMOVED: fold_removed(s, e); break;
    case RESV_CHANGED_OUTSIDE: fold_changed_outside(s, e); break;
    case RESV_REQUESTED: fold_requested(s, e); break;
    case RESV_APPLIED: fold_applied(s, e); break;
    case RESV_FAILED: fold_failed(s, e); break;
    case RESV_CHANGE_FORGOTTEN: fold_forgotten(s, e); break;
    case RESV_REJECTED: fold_rejected(s, e); break;
    default: break;
    }
}
