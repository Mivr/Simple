#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static bool core_fields_ok(const resv_core_t *c) {
    bool lang_ok = resv_lang_letters(c->lang) || (c->lang[0] == 0 && c->lang[1] == 0);
    if (resv_all_zero(c->id, sizeof c->id) || resv_all_zero(c->event, sizeof c->event)) return false;
    if (c->status != RESV_ACTIVE && c->status != RESV_CANCELLED) return false;
    if (c->party == 0 || c->arrival_min > RESV_ARRIVAL_MIRROR_MAX || !lang_ok) return false;
    if ((c->texts & ~RESV_T_ALL) != 0 || c->reserved != 0) return false;
    return c->created_utc > 0 && c->updated_utc >= c->created_utc;
}

static uint8_t changed_fields(const resv_core_t *old, const resv_core_t *now) {
    uint8_t f = resv_field_bits_of_texts((uint8_t)(old->texts ^ now->texts));
    if (!resv_same_id(old->event, now->event)) f |= RESV_F_EVENT;
    if (memcmp(old->table, now->table, sizeof old->table) != 0) f |= RESV_F_TABLE;
    if (old->party != now->party) f |= RESV_F_PARTY;
    if (old->arrival_min != now->arrival_min) f |= RESV_F_ARRIVAL;
    if (old->status != now->status) f |= RESV_F_STATUS;
    if (memcmp(old->lang, now->lang, sizeof old->lang) != 0) f |= RESV_F_GUEST;
    return f;
}

static void emit_outside(const resv_ctx_t *c, const uint8_t id[RESV_ID_BYTES], int64_t updated_utc, uint8_t fields) {
    resv_outside_t o;
    memset(&o, 0, sizeof o);
    memcpy(o.id, id, sizeof o.id);
    o.updated_utc = updated_utc;
    o.fields = fields;
    resv_emit(c, RESV_CHANGED_OUTSIDE, &o, sizeof o);
}

static uint8_t put_problem(const resv_ctx_t *c, const resv_core_t *put, uint32_t at) {
    if (!core_fields_ok(put)) return RESV_REJECT_BAD_FIELD;
    if (!resv_padded_text_ok(put->table, sizeof put->table)) return RESV_REJECT_BAD_TABLE;
    if (at == RESV_NO_SLOT && c->core->n_records >= RESV_CAP) return RESV_REJECT_FULL;
    return 0;
}

void resv_react_put(const resv_ctx_t *c) {
    resv_core_t put;
    const resv_record_t *rec;
    uint32_t at;
    uint8_t problem, fields;
    if (!ev_get(c->cmd, resv_row(RESV_PUT), &put, sizeof put)) return;
    at = resv_record_at(c->core, put.id);
    problem = put_problem(c, &put, at);
    if (problem != 0) {
        resv_reject(c, put.id, 0, problem, 0);
        return;
    }
    rec = at == RESV_NO_SLOT ? NULL : &c->core->rec[at];
    if (rec != NULL && memcmp(&rec->core, &put, sizeof put) == 0) return;
    resv_emit(c, RESV_SET, &put, sizeof put);
    if (rec == NULL || (rec->flags & RESV_REC_SEEN) == 0) return;
    fields = (uint8_t)(changed_fields(&rec->core, &put) & ~resv_waiting_fields(c->core, put.id));
    if (fields != 0) emit_outside(c, put.id, put.updated_utc, fields);
}

static uint8_t put_cancelled_problem(const resv_ctx_t *c, const resv_cancelled_t *put, uint32_t at) {
    if (resv_all_zero(put->id, sizeof put->id) || put->cancelled_utc <= 0) return RESV_REJECT_BAD_FIELD;
    if (at == RESV_NO_SLOT) return RESV_REJECT_UNKNOWN;
    if (c->core->rec[at].core.status != RESV_CANCELLED) return RESV_REJECT_NOT_CANCELLED;
    return 0;
}

void resv_react_put_cancelled(const resv_ctx_t *c) {
    resv_cancelled_t put;
    uint32_t at;
    uint8_t problem;
    if (!ev_get(c->cmd, resv_row(RESV_PUT_CANCELLED), &put, sizeof put)) return;
    at = resv_record_at(c->core, put.id);
    problem = put_cancelled_problem(c, &put, at);
    if (problem != 0) {
        resv_reject(c, put.id, 0, problem, 0);
    } else if (c->core->rec[at].cancelled_utc != put.cancelled_utc) {
        resv_emit(c, RESV_CANCELLED_AT, &put, sizeof put);
    }
}

void resv_react_drop(const resv_ctx_t *c) {
    resv_id_t drop;
    if (!ev_get(c->cmd, resv_row(RESV_DROP), &drop, sizeof drop)) return;
    if (resv_all_zero(drop.id, sizeof drop.id)) {
        resv_reject(c, drop.id, 0, RESV_REJECT_BAD_FIELD, 0);
    } else if (resv_record_at(c->core, drop.id) != RESV_NO_SLOT) {
        resv_emit(c, RESV_REMOVED, &drop, sizeof drop);
    }
}

static void dispatch(const resv_ctx_t *c) {
    switch (c->cmd->h.type) {
    case RESV_PUT: resv_react_put(c); break;
    case RESV_PUT_CANCELLED: resv_react_put_cancelled(c); break;
    case RESV_PUT_TEXT: resv_react_put_text(c); break;
    case RESV_DROP: resv_react_drop(c); break;
    case RESV_REQUEST: resv_react_request(c); break;
    case RESV_REQUEST_TEXT: resv_react_request_text(c); break;
    case RESV_APPLY: resv_react_apply(c); break;
    case RESV_FAIL: resv_react_fail(c); break;
    default: break;
    }
}

void resv_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    resv_ctx_t c;
    if (slices == NULL || e == NULL || out == NULL) return;
    c = (resv_ctx_t){slices[0], slices[1], slices[2], e, out};
    if (c.core == NULL || c.texts == NULL || c.calendar == NULL) return;
    dispatch(&c);
}
