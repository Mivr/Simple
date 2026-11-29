#include <string.h>

#include "systems/club/calendar/cal/src/cal_internal.h"

static cal_entry_t *claim_free_slot(cal_slice_t *s, const uint8_t *id) {
    uint32_t i;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        cal_entry_t *x = &s->ev[i];
        if (x->used) continue;
        memset(x, 0, sizeof *x);
        memcpy(x->core.id, id, sizeof x->core.id);
        x->used = true;
        s->n_events++;
        return x;
    }
    return NULL;
}

static cal_entry_t *entry_or_new(cal_slice_t *s, const uint8_t *id) {
    uint32_t i = cal_find(s, id);
    if (i != CAL_NOT_FOUND) return &s->ev[i];
    if (cal_is_full(s)) return NULL;
    return claim_free_slot(s, id);
}

static void fold_core(cal_slice_t *s, const ev_t *e) {
    cal_event_core_t c;
    cal_entry_t *x;
    if (!ev_get(e, cal_row(CAL_EVENT_SET), &c, sizeof c)) return;
    x = entry_or_new(s, c.id);
    if (x == NULL) {
        cal_count_unapplied(s);
        return;
    }
    memcpy(&x->core, &c, sizeof c);
}

static void fold_text(cal_slice_t *s, const ev_t *e, uint16_t type) {
    cal_event_text_t t;
    cal_entry_t *x;
    if (!ev_get(e, cal_row(type), &t, sizeof t)) return;
    x = entry_or_new(s, t.id);
    if (x == NULL) {
        cal_count_unapplied(s);
        return;
    }
    memcpy(type == CAL_EVENT_NAMED ? x->name : x->slug, t.text, CAL_TEXT);
}

static void fold_brand(cal_slice_t *s, const ev_t *e) {
    cal_brand_t b;
    if (!ev_get(e, cal_row(CAL_BRAND_SET), &b, sizeof b)) return;
    if (b.brand == 0 || b.brand > CAL_BRANDS_CAP) {
        cal_count_unapplied(s);
        return;
    }
    memcpy(&s->brand[b.brand - 1u], &b, sizeof b);
}

static void fold_removed(cal_slice_t *s, const ev_t *e) {
    cal_event_id_t r;
    uint32_t i;
    if (!ev_get(e, cal_row(CAL_EVENT_REMOVED), &r, sizeof r)) return;
    i = cal_find(s, r.id);
    if (i == CAL_NOT_FOUND) return;
    memset(&s->ev[i], 0, sizeof s->ev[i]);
    if (s->n_events > 0) s->n_events--;
}

static void fold_event_series(cal_slice_t *s, const ev_t *e) {
    cal_event_series_t p;
    cal_entry_t *x;
    if (!ev_get(e, cal_row(CAL_EVENT_SERIES_SET), &p, sizeof p)) return;
    x = entry_or_new(s, p.id);
    if (x == NULL) {
        cal_count_unapplied(s);
        return;
    }
    memcpy(x->series, p.series, sizeof x->series);
}

static void fold_rejected(cal_slice_t *s, const ev_t *e) {
    cal_rejected_t r;
    if (ev_get(e, cal_row(CAL_REJECTED), &r, sizeof r)) cal_count_unapplied(s);
}

void cal_fold(void *slice, const ev_t *e) {
    cal_slice_t *s = slice;
    if (s == NULL || e == NULL) return;
    switch (e->h.type) {
    case CAL_EVENT_SET: fold_core(s, e); break;
    case CAL_EVENT_NAMED:
    case CAL_EVENT_SLUGGED: fold_text(s, e, e->h.type); break;
    case CAL_BRAND_SET: fold_brand(s, e); break;
    case CAL_EVENT_REMOVED: fold_removed(s, e); break;
    case CAL_REJECTED: fold_rejected(s, e); break;
    case CAL_EVENT_SERIES_SET: fold_event_series(s, e); break;
    case CAL_SERIES_SET: cal_fold_series_set(s, e); break;
    case CAL_SERIES_REMOVED: cal_fold_series_removed(s, e); break;
    default: break;
    }
}
