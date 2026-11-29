#include <string.h>

#include "systems/club/calendar/cal/src/cal_check.h"
#include "systems/club/calendar/cal/src/cal_internal.h"

void cal_emit_reply(rx_emit_t *out, const ev_t *cmd, uint16_t type, const void *payload, size_t n) {
    ev_t fact;
    const ev_type_t *row = cal_row(type);
    if (row == NULL || !ev_put(&fact, row, payload, n)) return;
    fact.h.corr = cmd->h.corr;
    fact.h.mono_ms = cmd->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void cal_reject(rx_emit_t *out, const ev_t *cmd, const uint8_t *id, uint8_t reason) {
    cal_rejected_t r;
    memset(&r, 0, sizeof r);
    memcpy(r.id, id, sizeof r.id);
    r.reason = reason;
    cal_emit_reply(out, cmd, CAL_REJECTED, &r, sizeof r);
}

static bool rejected_for_room(const cal_slice_t *s, uint32_t at, rx_emit_t *out, const ev_t *cmd,
                              const uint8_t *id) {
    if (at != CAL_NOT_FOUND || !cal_is_full(s)) return false;
    cal_reject(out, cmd, id, CAL_REJECT_FULL);
    return true;
}

static void react_put_event(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    cal_event_core_t c;
    uint8_t problem;
    uint32_t at;
    if (!ev_get(cmd, cal_row(CAL_PUT_EVENT), &c, sizeof c)) return;
    problem = cal_core_problem(s, &c);
    if (problem != CAL_VALID) {
        cal_reject(out, cmd, c.id, problem);
        return;
    }
    at = cal_find(s, c.id);
    if (rejected_for_room(s, at, out, cmd, c.id)) return;
    if (at != CAL_NOT_FOUND && memcmp(&s->ev[at].core, &c, sizeof c) == 0) return;
    cal_emit_reply(out, cmd, CAL_EVENT_SET, &c, sizeof c);
}

static void react_put_text(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out, bool is_slug) {
    cal_event_text_t t;
    uint32_t at;
    if (!ev_get(cmd, cal_row(is_slug ? CAL_PUT_SLUG : CAL_PUT_NAME), &t, sizeof t)) return;
    if (!cal_text_is_valid(t.text, sizeof t.text)) {
        cal_reject(out, cmd, t.id, CAL_REJECT_BAD_TEXT);
        return;
    }
    at = cal_find(s, t.id);
    if (rejected_for_room(s, at, out, cmd, t.id)) return;
    if (at != CAL_NOT_FOUND && memcmp(is_slug ? s->ev[at].slug : s->ev[at].name, t.text, CAL_TEXT) == 0) return;
    cal_emit_reply(out, cmd, is_slug ? CAL_EVENT_SLUGGED : CAL_EVENT_NAMED, &t, sizeof t);
}

static void react_put_brand(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    cal_brand_t b;
    uint8_t problem;
    if (!ev_get(cmd, cal_row(CAL_PUT_BRAND), &b, sizeof b)) return;
    problem = cal_brand_problem(&b);
    if (problem != CAL_VALID) {
        uint8_t id[16] = {0};
        id[0] = b.brand;
        cal_reject(out, cmd, id, problem);
        return;
    }
    if (memcmp(&s->brand[b.brand - 1u], &b, sizeof b) == 0) return;
    cal_emit_reply(out, cmd, CAL_BRAND_SET, &b, sizeof b);
}

static void react_drop_event(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    cal_event_id_t d;
    if (!ev_get(cmd, cal_row(CAL_DROP_EVENT), &d, sizeof d)) return;
    if (cal_find(s, d.id) == CAL_NOT_FOUND) return;
    cal_emit_reply(out, cmd, CAL_EVENT_REMOVED, &d, sizeof d);
}

void cal_import_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const cal_slice_t *s;
    if (slices == NULL || slices[0] == NULL || e == NULL || out == NULL) return;
    s = slices[0];
    switch (e->h.type) {
    case CAL_PUT_EVENT: react_put_event(s, e, out); break;
    case CAL_PUT_NAME: react_put_text(s, e, out, false); break;
    case CAL_PUT_SLUG: react_put_text(s, e, out, true); break;
    case CAL_PUT_BRAND: react_put_brand(s, e, out); break;
    case CAL_DROP_EVENT: react_drop_event(s, e, out); break;
    case CAL_PUT_EVENT_SERIES: cal_react_event_series(s, e, out); break;
    case CAL_PUT_SERIES: cal_react_put_series(s, e, out); break;
    case CAL_DROP_SERIES: cal_react_drop_series(s, e, out); break;
    case CAL_DROP_EVENT_GAP: cal_react_event_gap(s, e, out); break;
    case CAL_DROP_SERIES_GAP: cal_react_series_gap(s, e, out); break;
    default: break;
    }
}
