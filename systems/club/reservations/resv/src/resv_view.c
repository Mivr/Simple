#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static const resv_record_t *record_of(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    uint32_t at = resv_record_at(s, id);
    return at == RESV_NO_SLOT ? NULL : &s->rec[at];
}

bool resv_view(const resv_slice_t *s, const uint8_t id[16], resv_view_t *out) {
    if (s == NULL || id == NULL || out == NULL) return false;
    return resv_view_of(s, record_of(s, id), id, out);
}

static const resv_change_t *booking_base_of(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES]) {
    const resv_change_t *c;
    for (c = resv_next_of(s, id, 0); c != NULL; c = resv_next_of(s, id, c->request.change)) {
        if (resv_is_booking_base(s, c)) return c;
    }
    return NULL;
}

static const resv_change_t *newest_covering(const resv_slice_t *s, const uint8_t id[RESV_ID_BYTES], uint8_t field) {
    const resv_change_t *best = NULL;
    uint32_t i;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (c->state != RESV_CHANGE_WAITING || (c->request.fields & resv_field_bit_of_text(field)) == 0) continue;
        if (best != NULL && c->request.change <= best->request.change) continue;
        if (resv_same_id(c->request.resv, id)) best = c;
    }
    return best;
}

core_str_t resv_view_text(const resv_slice_t *s, const resv_texts_t *t, const uint8_t id[16], uint8_t field) {
    const core_str_t none = {NULL, 0};
    const resv_record_t *rec;
    const resv_change_t *c;
    resv_view_t v;
    if (s == NULL || t == NULL || id == NULL || resv_text_bit(field) == 0) return none;
    rec = record_of(s, id);
    if (!resv_view_of(s, rec, id, &v)) return none;
    c = newest_covering(s, id, field);
    if (c == NULL && rec == NULL) c = booking_base_of(s, id);
    if (c != NULL) return resv_change_text(t, c, field);
    if ((rec->core.texts & resv_text_bit(field)) == 0) return none;
    return resv_blob_text(t, id, RESV_OWNER_RECORD, field);
}

size_t resv_history(const resv_slice_t *s, const uint8_t id[16], const resv_change_t **out, size_t cap) {
    const resv_change_t *c;
    size_t n = 0;
    if (s == NULL || id == NULL) return 0;
    for (c = resv_next_of(s, id, 0); c != NULL; c = resv_next_of(s, id, c->request.change)) {
        if (out != NULL && n < cap) out[n] = c;
        n++;
    }
    return n;
}

const resv_change_t *resv_change(const resv_slice_t *s, uint32_t change) {
    uint32_t at;
    if (s == NULL) return NULL;
    at = resv_change_at(s, change);
    return at == RESV_NO_SLOT ? NULL : &s->change[at];
}

static void fill_outbound(const resv_texts_t *t, const resv_change_t *c, resv_outbound_t *out) {
    uint8_t field;
    memset(out, 0, sizeof *out);
    out->request = c->request;
    for (field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        out->text[field - 1u] = resv_change_text(t, c, field);
    }
}

bool resv_next_change(const resv_slice_t *s, const resv_texts_t *t, resv_outbound_t *out) {
    const resv_change_t *best = NULL;
    uint32_t i;
    if (s == NULL || t == NULL || out == NULL) return false;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (best != NULL && c->request.change >= best->request.change) continue;
        if (resv_change_ready(s, t, c)) best = c;
    }
    if (best == NULL) return false;
    fill_outbound(t, best, out);
    return true;
}

bool resv_outbound(const resv_slice_t *s, const resv_texts_t *t, uint32_t change, resv_outbound_t *out) {
    const resv_change_t *c = resv_change(s, change);
    if (c == NULL || t == NULL || out == NULL || !resv_change_ready(s, t, c)) return false;
    fill_outbound(t, c, out);
    return true;
}
