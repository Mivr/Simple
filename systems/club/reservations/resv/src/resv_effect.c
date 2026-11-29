#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

void resv_core_from_booking(const resv_request_t *r, uint8_t status, resv_core_t *core) {
    memset(core, 0, sizeof *core);
    memcpy(core->id, r->resv, sizeof core->id);
    memcpy(core->event, r->event, sizeof core->event);
    memcpy(core->table, r->table, sizeof core->table);
    core->created_utc = r->at_utc;
    core->updated_utc = r->at_utc;
    core->arrival_min = r->arrival_min;
    core->party = r->party;
    core->status = status;
    memcpy(core->lang, r->lang, sizeof core->lang);
    core->texts = r->texts;
}

static void apply_update(const resv_request_t *r, resv_core_t *core) {
    if ((r->fields & RESV_F_TABLE) != 0) memcpy(core->table, r->table, sizeof core->table);
    if ((r->fields & RESV_F_PARTY) != 0) core->party = r->party;
    if ((r->fields & RESV_F_ARRIVAL) != 0) core->arrival_min = r->arrival_min;
    if ((r->fields & RESV_F_NOTES) != 0) {
        core->texts = (uint8_t)((core->texts & ~RESV_T_NOTES) | (r->texts & RESV_T_NOTES));
    }
}

void resv_apply_request(const resv_request_t *r, resv_core_t *core, int64_t *cancelled_utc) {
    if (r->kind == RESV_UPDATE) {
        apply_update(r, core);
    } else if (r->kind == RESV_CANCEL) {
        core->status = RESV_CANCELLED;
        core->texts |= RESV_T_REASON;
        *cancelled_utc = r->at_utc;
    } else if (r->kind == RESV_REINSTATE) {
        core->status = RESV_ACTIVE;
        core->texts = (uint8_t)(core->texts & ~RESV_T_REASON);
        *cancelled_utc = 0;
    } else if (r->kind == RESV_BOOK) {
        resv_core_from_booking(r, RESV_ACTIVE, core);
        *cancelled_utc = 0;
    }
}

const resv_change_t *resv_next_of(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES], uint32_t after) {
    const resv_change_t *best = NULL;
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (c->state == RESV_CHANGE_FREE || c->request.change <= after) continue;
        if (best != NULL && c->request.change >= best->request.change) continue;
        if (resv_same_id(c->request.resv, id)) best = c;
    }
    return best;
}

uint8_t resv_waiting_fields(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    uint8_t fields = 0;
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (c->state == RESV_CHANGE_WAITING && resv_same_id(c->request.resv, id)) fields |= c->request.fields;
    }
    return fields;
}

static const resv_change_t *booking_of(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        bool open = c->state == RESV_CHANGE_WAITING || c->state == RESV_CHANGE_FAILED;
        if (open && c->request.kind == RESV_BOOK && resv_same_id(c->request.resv, id)) return c;
    }
    return NULL;
}

static bool view_base(const resv_slice_t *s, const resv_record_t *rec, const uint8_t id[RESV_ID_BYTES],
                      const resv_change_t **base, resv_view_t *out) {
    memset(out, 0, sizeof *out);
    *base = NULL;
    if (rec != NULL) {
        out->core = rec->core;
        out->cancelled_utc = rec->cancelled_utc;
        out->outside_utc = rec->outside_utc;
        out->outside_fields = rec->outside_fields;
        return true;
    }
    *base = booking_of(s, id);
    if (*base == NULL) return false;
    resv_core_from_booking(&(*base)->request,
                           (*base)->state == RESV_CHANGE_FAILED ? RESV_NOT_BOOKED : RESV_ACTIVE, &out->core);
    return true;
}

static uint8_t mark_of(const resv_change_t *newest, bool waiting) {
    if (waiting) return RESV_MARK_WAITING;
    if (newest != NULL && newest->state == RESV_CHANGE_FAILED) return RESV_MARK_FAILED;
    return RESV_IN_SYNC;
}

bool resv_view_of(const resv_slice_t *s, const resv_record_t *rec, const uint8_t id[RESV_ID_BYTES],
                  resv_view_t *out) {
    const resv_change_t *base, *c, *newest = NULL;
    bool waiting = false;
    if (!view_base(s, rec, id, &base, out)) return false;
    for (c = resv_next_of(s, id, 0); c != NULL; c = resv_next_of(s, id, c->request.change)) {
        newest = c;
        out->last_change = c->request.change;
        if (c->state != RESV_CHANGE_WAITING) continue;
        waiting = true;
        out->waiting_fields |= c->request.fields;
        if (c != base) resv_apply_request(&c->request, &out->core, &out->cancelled_utc);
    }
    out->mark = mark_of(newest, waiting);
    return true;
}

bool resv_is_booking_base(const resv_slice_t *s, const resv_change_t *c) {
    bool open = c->state == RESV_CHANGE_WAITING || c->state == RESV_CHANGE_FAILED;
    return open && c->request.kind == RESV_BOOK && resv_record_at(s, c->request.resv) == RESV_NO_SLOT;
}

bool resv_candidate_view(const resv_slice_t *s, uint32_t k, resv_view_t *out) {
    const resv_change_t *c;
    if (k < RESV_CAP) {
        const resv_record_t *rec = &s->rec[k];
        return (rec->flags & RESV_REC_USED) != 0 && resv_view_of(s, rec, rec->core.id, out);
    }
    if (k >= RESV_CANDIDATES) return false;
    c = &s->change[k - RESV_CAP];
    return resv_is_booking_base(s, c) && resv_view_of(s, NULL, c->request.resv, out);
}

bool resv_texts_complete(const resv_texts_t *t, const resv_change_t *c) {
    uint8_t field;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        if ((c->request.texts & resv_text_bit(field)) != 0 && resv_change_text(t, c, field).len == 0) return false;
    }
    return true;
}

static bool older_waiting(const resv_slice_t *s, const resv_change_t *c) {
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *o = &s->change[i];
        if (o->state == RESV_CHANGE_WAITING && o->request.change < c->request.change &&
            resv_same_id(o->request.resv, c->request.resv)) {
            return true;
        }
    }
    return false;
}

bool resv_change_ready(const resv_slice_t *s, const resv_texts_t *t, const resv_change_t *c) {
    return c->state == RESV_CHANGE_WAITING && resv_texts_complete(t, c) && !older_waiting(s, c);
}

uint32_t resv_bookings_waiting(const resv_slice_t *s) {
    uint32_t i, n = 0;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (c->state == RESV_CHANGE_WAITING && resv_is_booking_base(s, c)) n++;
    }
    return n;
}

bool resv_table_taken(const resv_slice_t *s, const uint8_t self[RESV_ID_BYTES], const uint8_t event[RESV_ID_BYTES],
                      const char table[RESV_TABLE_BYTES]) {
    resv_view_t v;
    uint32_t k;
    for (k = 0; k < RESV_CANDIDATES; k++) {
        if (!resv_candidate_view(s, k, &v) || v.core.status != RESV_ACTIVE) continue;
        if (resv_same_id(v.core.id, self) || !resv_same_id(v.core.event, event)) continue;
        if (memcmp(v.core.table, table, RESV_TABLE_BYTES) == 0) return true;
    }
    return false;
}
