#include <string.h>

#include "systems/club/calendar/cal/src/cal_check.h"
#include "systems/club/calendar/cal/src/cal_internal.h"

static bool series_is_unchanged(const cal_slice_t *s, uint32_t at, const uint8_t *series) {
    if (at == CAL_NOT_FOUND) return cal_id_is_zero(series);
    return memcmp(s->ev[at].series, series, sizeof s->ev[at].series) == 0;
}

void cal_react_event_series(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    cal_event_series_t p;
    uint32_t at;
    if (!ev_get(cmd, cal_row(CAL_PUT_EVENT_SERIES), &p, sizeof p)) return;
    at = cal_find(s, p.id);
    if (at == CAL_NOT_FOUND && !cal_id_is_zero(p.series) && cal_is_full(s)) {
        cal_reject(out, cmd, p.id, CAL_REJECT_FULL);
        return;
    }
    if (series_is_unchanged(s, at, p.series)) return;
    cal_emit_reply(out, cmd, CAL_EVENT_SERIES_SET, &p, sizeof p);
}

static uint8_t series_problem(const cal_slice_t *s, const cal_series_t *p, uint32_t at) {
    if (cal_id_is_zero(p->id)) return CAL_REJECT_BAD_SERIES;
    if (!cal_text_is_valid(p->name, sizeof p->name)) return CAL_REJECT_BAD_TEXT;
    if (at == CAL_SERIES_NOT_FOUND && s->n_series >= CAL_SERIES_CAP) return CAL_REJECT_FULL;
    return CAL_VALID;
}

void cal_react_put_series(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    cal_series_t p;
    uint32_t at;
    uint8_t problem;
    if (!ev_get(cmd, cal_row(CAL_PUT_SERIES), &p, sizeof p)) return;
    at = cal_find_series(s, p.id);
    problem = series_problem(s, &p, at);
    if (problem != CAL_VALID) {
        cal_reject(out, cmd, p.id, problem);
        return;
    }
    if (at != CAL_SERIES_NOT_FOUND && memcmp(&s->series[at], &p, sizeof p) == 0) return;
    cal_emit_reply(out, cmd, CAL_SERIES_SET, &p, sizeof p);
}

void cal_react_drop_series(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    cal_series_id_t d;
    if (!ev_get(cmd, cal_row(CAL_DROP_SERIES), &d, sizeof d)) return;
    if (cal_find_series(s, d.id) == CAL_SERIES_NOT_FOUND) return;
    cal_emit_reply(out, cmd, CAL_SERIES_REMOVED, &d, sizeof d);
}
