#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

typedef struct {
    textparts_part_t part;
    uint8_t mode;
    size_t base;
} incoming_t;

static bool is_last(const textparts_part_t *p) {
    return p->part + 1u == p->n_parts;
}

static bool part_shape_ok(const textparts_part_t *p) {
    return textparts_part_ok(p) && resv_text_bit(p->field) != 0;
}

static uint8_t assembly_problem(const resv_texts_t *t, incoming_t *in, uint8_t kind) {
    in->mode = resv_text_mode(t, &in->part, kind, kind == RESV_OWNER_RECORD, &in->base);
    if (in->mode == RESV_MODE_NONE) return RESV_REJECT_TEXT_ORDER;
    if (in->base + in->part.len > resv_text_max(in->part.field)) return RESV_REJECT_BAD_TEXT;
    return 0;
}

static bool pool_too_small(const resv_texts_t *t, const incoming_t *in, uint8_t kind) {
    const textparts_part_t *p = &in->part;
    return is_last(p) && !resv_blob_fits(t, p->owner, kind, p->field, in->base + p->len);
}

static uint8_t put_text_problem(const resv_ctx_t *c, incoming_t *in, const resv_record_t *rec) {
    if (!part_shape_ok(&in->part)) return RESV_REJECT_BAD_TEXT;
    if (rec == NULL) return RESV_REJECT_UNKNOWN;
    if ((rec->core.texts & resv_text_bit(in->part.field)) == 0) return RESV_REJECT_BAD_TEXT;
    return assembly_problem(c->texts, in, RESV_OWNER_RECORD);
}

static bool half_received_here(const resv_stage_t *st, const textparts_part_t *p) {
    return st->kind == RESV_OWNER_RECORD && st->field == p->field && resv_same_id(st->owner, p->owner) &&
           st->state.n_parts != 0;
}

static bool repeats_stored(const resv_ctx_t *c, const incoming_t *in) {
    const textparts_part_t *p = &in->part;
    if (in->mode == RESV_MODE_CONTINUE) return false;
    if (p->part == 0 && half_received_here(&c->texts->stage, p)) return false;
    return resv_part_matches_stored(resv_blob_text(c->texts, p->owner, RESV_OWNER_RECORD, p->field), p);
}

static bool completes_stored(const resv_ctx_t *c, const incoming_t *in) {
    const textparts_part_t *p = &in->part;
    core_str_t stored = resv_blob_text(c->texts, p->owner, RESV_OWNER_RECORD, p->field);
    const char *prefix = in->mode == RESV_MODE_CONTINUE ? c->texts->stage.text : stored.ptr;
    if (stored.len != in->base + p->len) return false;
    if (in->base > 0 && memcmp(prefix, stored.ptr, in->base) != 0) return false;
    return memcmp(p->text, stored.ptr + in->base, p->len) == 0;
}

static void maybe_outside(const resv_ctx_t *c, const incoming_t *in, const resv_record_t *rec) {
    const textparts_part_t *p = &in->part;
    resv_outside_t o;
    uint8_t bit = resv_field_bit_of_text(p->field);
    if (!is_last(p) || (rec->flags & RESV_REC_SEEN) == 0 || (rec->flags & RESV_REC_FRESH) != 0) return;
    if (completes_stored(c, in)) return;
    if ((resv_waiting_fields(c->core, p->owner) & bit) != 0) return;
    memset(&o, 0, sizeof o);
    memcpy(o.id, p->owner, sizeof o.id);
    o.updated_utc = rec->core.updated_utc;
    o.fields = bit;
    resv_emit(c, RESV_CHANGED_OUTSIDE, &o, sizeof o);
}

void resv_react_put_text(const resv_ctx_t *c) {
    incoming_t in;
    const resv_record_t *rec;
    uint32_t at;
    uint8_t problem;
    if (!ev_get(c->cmd, resv_row(RESV_PUT_TEXT), &in.part, sizeof in.part)) return;
    at = resv_record_at(c->core, in.part.owner);
    rec = at == RESV_NO_SLOT ? NULL : &c->core->rec[at];
    problem = put_text_problem(c, &in, rec);
    if (problem == 0 && repeats_stored(c, &in)) return;
    if (problem == 0 && pool_too_small(c->texts, &in, RESV_OWNER_RECORD)) problem = RESV_REJECT_TEXTS_FULL;
    if (problem != 0) {
        resv_reject(c, in.part.owner, 0, problem, in.part.field);
        return;
    }
    resv_emit(c, RESV_TEXT_SET, &in.part, sizeof in.part);
    maybe_outside(c, &in, rec);
}

static const resv_change_t *change_of_owner(const resv_slice_t *s, const uint8_t owner[RESV_ID_BYTES],
                                            uint32_t *change) {
    uint32_t at;
    *change = 0;
    if (!club_id_to_u32(owner, change)) return NULL;
    at = resv_change_at(s, *change);
    return at == RESV_NO_SLOT ? NULL : &s->change[at];
}

static uint8_t request_text_problem(const resv_ctx_t *c, incoming_t *in, const resv_change_t *ch) {
    const textparts_part_t *p = &in->part;
    if (!part_shape_ok(p)) return RESV_REJECT_BAD_TEXT;
    if (ch == NULL) return RESV_REJECT_UNKNOWN;
    if (ch->state != RESV_CHANGE_WAITING) return RESV_REJECT_NOT_WAITING;
    if ((ch->request.texts & resv_text_bit(p->field)) == 0) return RESV_REJECT_BAD_TEXT;
    if (resv_change_text(c->texts, ch, p->field).len > 0) return RESV_REJECT_BAD_TEXT;
    return assembly_problem(c->texts, in, RESV_OWNER_CHANGE);
}

void resv_react_request_text(const resv_ctx_t *c) {
    incoming_t in;
    const resv_change_t *ch;
    uint32_t change;
    uint8_t problem;
    if (!ev_get(c->cmd, resv_row(RESV_REQUEST_TEXT), &in.part, sizeof in.part)) return;
    ch = change_of_owner(c->core, in.part.owner, &change);
    problem = request_text_problem(c, &in, ch);
    if (problem == 0 && pool_too_small(c->texts, &in, RESV_OWNER_CHANGE)) problem = RESV_REJECT_TEXTS_FULL;
    if (problem != 0) {
        resv_reject(c, ch == NULL ? NULL : ch->request.resv, change, problem, in.part.field);
        return;
    }
    resv_emit(c, RESV_REQUEST_TEXT_SET, &in.part, sizeof in.part);
}
