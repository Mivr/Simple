#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static bool listed(const resv_view_t *v, const uint8_t event[RESV_ID_BYTES], bool with_cancelled) {
    if (!resv_same_id(v->core.event, event)) return false;
    if (v->core.status == RESV_ACTIVE || v->core.status == RESV_NOT_BOOKED) return true;
    return with_cancelled && v->core.status == RESV_CANCELLED;
}

static int compare_views(const resv_view_t *a, const resv_view_t *b) {
    int by_table;
    if (a->core.arrival_min != b->core.arrival_min) return a->core.arrival_min < b->core.arrival_min ? -1 : 1;
    by_table = memcmp(a->core.table, b->core.table, sizeof a->core.table);
    if (by_table != 0) return by_table;
    return memcmp(a->core.id, b->core.id, sizeof a->core.id);
}

static void keep_in_order(resv_view_t *out, size_t cap, size_t *kept, const resv_view_t *v) {
    size_t k = *kept < cap ? *kept : cap - 1u;
    if (*kept >= cap && compare_views(v, &out[cap - 1u]) >= 0) return;
    while (k > 0 && compare_views(v, &out[k - 1u]) < 0) {
        out[k] = out[k - 1u];
        k--;
    }
    out[k] = *v;
    if (*kept < cap) (*kept)++;
}

size_t resv_list_event(const resv_slice_t *s, const uint8_t event[16], bool with_cancelled, resv_view_t *out,
                       size_t cap) {
    resv_view_t v;
    size_t total = 0, kept = 0;
    uint32_t k;
    if (s == NULL || event == NULL) return 0;
    if (out == NULL) cap = 0;
    for (k = 0; k < RESV_CANDIDATES; k++) {
        if (!resv_candidate_view(s, k, &v) || !listed(&v, event, with_cancelled)) continue;
        total++;
        if (cap > 0) keep_in_order(out, cap, &kept, &v);
    }
    return total;
}

static bool newest_of_its_reservation(const resv_slice_t *s, const resv_change_t *c) {
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *o = &s->change[i];
        if (o->state != RESV_CHANGE_FREE && o->request.change > c->request.change &&
            resv_same_id(o->request.resv, c->request.resv)) {
            return false;
        }
    }
    return true;
}

static uint32_t failed_marks(const resv_slice_t *s) {
    uint32_t i, n = 0;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (c->state != RESV_CHANGE_FAILED || !newest_of_its_reservation(s, c)) continue;
        if (resv_waiting_fields(s, c->request.resv) == 0) n++;
    }
    return n;
}

void resv_counts(const resv_slice_t *s, resv_counts_t *out) {
    uint32_t i;
    if (out == NULL) return;
    memset(out, 0, sizeof *out);
    if (s == NULL) return;
    out->records = s->n_records;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        if (s->change[i].state == RESV_CHANGE_WAITING) out->waiting++;
    }
    out->failed = failed_marks(s);
    out->bookings_waiting = resv_bookings_waiting(s);
}

static const uint8_t *next_id_after(const resv_slice_t *s, const uint8_t *after) {
    const uint8_t *best = NULL;
    uint32_t i;
    for (i = 0; i < RESV_CAP; i++) {
        const uint8_t *id = s->rec[i].core.id;
        if ((s->rec[i].flags & RESV_REC_USED) == 0) continue;
        if (after != NULL && memcmp(id, after, RESV_ID_BYTES) <= 0) continue;
        if (best == NULL || memcmp(id, best, RESV_ID_BYTES) < 0) best = id;
    }
    return best;
}

size_t resv_record_ids(const resv_slice_t *s, const uint8_t after[16], uint8_t out[][16], size_t cap) {
    const uint8_t *last = after;
    size_t n = 0;
    if (s == NULL || out == NULL) return 0;
    while (n < cap) {
        const uint8_t *id = next_id_after(s, last);
        if (id == NULL) break;
        memcpy(out[n++], id, RESV_ID_BYTES);
        last = id;
    }
    return n;
}
