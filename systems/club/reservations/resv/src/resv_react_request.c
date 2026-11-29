#include <string.h>

#include "systems/club/reservations/resv/src/resv_internal.h"

static const uint64_t fnv_offset = 0xcbf29ce484222325u;
static const uint64_t fnv_prime = 0x100000001b3u;

static bool masks_fit_kind(const resv_request_t *r) {
    uint8_t notes = r->texts & RESV_T_NOTES;
    uint8_t guest = RESV_T_NAME | RESV_T_PHONE | RESV_T_EMAIL | RESV_T_NOTES;
    switch (r->kind) {
    case RESV_UPDATE:
        return r->fields != 0 && (r->fields & ~RESV_F_UPDATABLE) == 0 && (r->texts & ~RESV_T_NOTES) == 0 &&
               (notes == 0 || (r->fields & RESV_F_NOTES) != 0);
    case RESV_CANCEL: return r->fields == RESV_F_STATUS && r->texts == RESV_T_REASON;
    case RESV_REINSTATE: return r->fields == RESV_F_STATUS && r->texts == 0;
    case RESV_BOOK: return r->fields == RESV_F_BOOK && (r->texts & RESV_T_NAME) != 0 && (r->texts & ~guest) == 0;
    default: return false;
    }
}

static bool ids_fit_kind(const resv_request_t *r) {
    if (r->kind == RESV_BOOK) return resv_all_zero(r->resv, sizeof r->resv) && resv_lang_letters(r->lang);
    return !resv_all_zero(r->resv, sizeof r->resv) && resv_all_zero(r->event, sizeof r->event) &&
           resv_all_zero(r->lang, sizeof r->lang);
}

static bool values_fit_fields(const resv_request_t *r) {
    if ((r->fields & RESV_F_TABLE) == 0 && !resv_all_zero(r->table, sizeof r->table)) return false;
    if ((r->fields & RESV_F_PARTY) == 0 && r->party != 0) return false;
    return (r->fields & RESV_F_ARRIVAL) != 0 || r->arrival_min == 0;
}

static bool request_shape_ok(const resv_request_t *r) {
    if (r->kind < RESV_UPDATE || r->kind > RESV_BOOK || r->at_utc <= 0 || r->change != 0) return false;
    if ((r->texts & ~RESV_T_ALL) != 0) return false;
    return ids_fit_kind(r) && masks_fit_kind(r) && values_fit_fields(r);
}

static uint8_t state_problem(const resv_ctx_t *c, const resv_request_t *r, resv_view_t *v) {
    uint32_t at;
    if (r->kind == RESV_BOOK) return 0;
    at = resv_record_at(c->core, r->resv);
    if (!resv_view_of(c->core, at == RESV_NO_SLOT ? NULL : &c->core->rec[at], r->resv, v)) return RESV_REJECT_UNKNOWN;
    if (v->core.status == RESV_NOT_BOOKED) return RESV_REJECT_UNKNOWN;
    if (r->kind == RESV_REINSTATE) return v->core.status == RESV_CANCELLED ? 0 : RESV_REJECT_NOT_CANCELLED;
    return v->core.status == RESV_ACTIVE ? 0 : RESV_REJECT_NOT_ACTIVE;
}

static uint8_t value_problem(const resv_request_t *r) {
    bool party = (r->fields & RESV_F_PARTY) != 0, arrival = (r->fields & RESV_F_ARRIVAL) != 0;
    if (party && (r->party < RESV_PARTY_MIN || r->party > RESV_PARTY_MAX)) return RESV_REJECT_BAD_PARTY;
    if (arrival && r->arrival_min > RESV_ARRIVAL_LOCAL_MAX) return RESV_REJECT_BAD_ARRIVAL;
    if ((r->fields & RESV_F_TABLE) != 0 && !resv_padded_text_ok(r->table, sizeof r->table)) {
        return RESV_REJECT_BAD_TABLE;
    }
    return 0;
}

static uint8_t event_problem(const resv_ctx_t *c, const resv_request_t *r, const resv_view_t *v) {
    const uint8_t *event = r->kind == RESV_BOOK ? r->event : v->core.event;
    const cal_entry_t *entry = cal_event(c->calendar, event);
    if (entry == NULL || entry->core.brand == 0) return RESV_REJECT_NO_EVENT;
    if (r->kind == RESV_BOOK && entry->core.end_utc <= r->at_utc) return RESV_REJECT_EVENT_ENDED;
    return 0;
}

static uint8_t table_problem(const resv_ctx_t *c, const resv_request_t *r, const resv_view_t *v) {
    bool moves = r->kind == RESV_UPDATE && (r->fields & RESV_F_TABLE) != 0;
    bool book = r->kind == RESV_BOOK;
    const char *table = moves || book ? r->table : v->core.table;
    if (!moves && !book && r->kind != RESV_REINSTATE) return 0;
    if (!resv_table_taken(c->core, r->resv, book ? r->event : v->core.event, table)) return 0;
    return RESV_REJECT_TABLE_TAKEN;
}

static uint32_t forgettable_change(const resv_slice_t *s, uint8_t state) {
    uint32_t i, best = RESV_NO_SLOT;
    for (i = 0; i < RESV_CHANGES_CAP; i++) {
        const resv_change_t *c = &s->change[i];
        if (c->state != state) continue;
        if (best == RESV_NO_SLOT || c->request.change < s->change[best].request.change) best = i;
    }
    return best;
}

static uint8_t room_problem(const resv_ctx_t *c, const resv_request_t *r, uint32_t *forget) {
    *forget = RESV_NO_SLOT;
    if (r->kind == RESV_BOOK && c->core->n_records + resv_bookings_waiting(c->core) >= RESV_CAP) {
        return RESV_REJECT_FULL;
    }
    if (resv_free_change_at(c->core) != RESV_NO_SLOT) return 0;
    *forget = forgettable_change(c->core, RESV_CHANGE_APPLIED);
    if (*forget == RESV_NO_SLOT) *forget = forgettable_change(c->core, RESV_CHANGE_FAILED);
    return *forget == RESV_NO_SLOT ? RESV_REJECT_CHANGES_FULL : 0;
}

static uint8_t request_problem(const resv_ctx_t *c, const resv_request_t *r, resv_view_t *v, uint32_t *forget) {
    uint8_t problem;
    memset(v, 0, sizeof *v);
    *forget = RESV_NO_SLOT;
    if (!request_shape_ok(r)) return RESV_REJECT_BAD_FIELD;
    problem = state_problem(c, r, v);
    if (problem == 0) problem = value_problem(r);
    if (problem == 0) problem = event_problem(c, r, v);
    if (problem == 0) problem = table_problem(c, r, v);
    if (problem == 0) problem = room_problem(c, r, forget);
    return problem;
}

static uint64_t fnv1a(uint64_t h, const uint8_t *bytes, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) h = (h ^ bytes[i]) * fnv_prime;
    return h;
}

static void put_big_endian(uint8_t *out, uint64_t v) {
    int i;
    for (i = 7; i >= 0; i--) {
        out[i] = (uint8_t)(v & 0xFFu);
        v >>= 8;
    }
}

void resv_booking_id(resv_request_t *r) {
    uint8_t bytes[sizeof *r];
    uint64_t first, second;
    memset(r->resv, 0, sizeof r->resv);
    memcpy(bytes, r, sizeof bytes);
    first = fnv1a(fnv_offset, bytes, sizeof bytes);
    second = fnv1a(first, bytes, sizeof bytes);
    put_big_endian(r->resv, first);
    put_big_endian(r->resv + 8, second);
    r->resv[6] = (uint8_t)((r->resv[6] & 0x0Fu) | 0x80u);
    r->resv[8] = (uint8_t)((r->resv[8] & 0x3Fu) | 0x80u);
}

static void emit_forgotten(const resv_ctx_t *c, uint32_t forget) {
    resv_change_id_t f;
    if (forget == RESV_NO_SLOT) return;
    memset(&f, 0, sizeof f);
    f.change = c->core->change[forget].request.change;
    resv_emit(c, RESV_CHANGE_FORGOTTEN, &f, sizeof f);
}

void resv_react_request(const resv_ctx_t *c) {
    resv_request_t r;
    resv_view_t v;
    uint32_t forget;
    uint8_t problem;
    if (!ev_get(c->cmd, resv_row(RESV_REQUEST), &r, sizeof r)) return;
    problem = request_problem(c, &r, &v, &forget);
    if (problem != 0) {
        resv_reject(c, r.resv, 0, problem, 0);
        return;
    }
    emit_forgotten(c, forget);
    r.change = c->core->last_change + 1u;
    if (r.kind == RESV_BOOK) {
        resv_booking_id(&r);
    } else {
        memcpy(r.event, v.core.event, sizeof r.event);
    }
    resv_emit(c, RESV_REQUESTED, &r, sizeof r);
}
