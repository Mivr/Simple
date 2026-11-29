#include <string.h>

#include "systems/club/calendar/cal/src/cal_internal.h"

enum { GAP_BOUNDS_KNOWN = CAL_GAP_FROM_LOWEST | CAL_GAP_TO_HIGHEST };

static bool gap_is_malformed(const cal_gap_t *g) {
    size_t i;
    for (i = 0; i < sizeof g->reserved; i++) {
        if (g->reserved[i] != 0) return true;
    }
    return (g->bounds & ~GAP_BOUNDS_KNOWN) != 0;
}

static bool gap_holds(const cal_gap_t *g, const uint8_t *id) {
    bool above = (g->bounds & CAL_GAP_FROM_LOWEST) != 0 || memcmp(g->after, id, CLUB_ID_BYTES) < 0;
    bool below = (g->bounds & CAL_GAP_TO_HIGHEST) != 0 || memcmp(id, g->before, CLUB_ID_BYTES) < 0;
    return above && below;
}

static bool comes_next(const cal_gap_t *g, const uint8_t *id, const uint8_t *last, const uint8_t *best) {
    if (!gap_holds(g, id)) return false;
    if (last != NULL && memcmp(id, last, CLUB_ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(id, best, CLUB_ID_BYTES) < 0;
}

static const uint8_t *next_event_inside(const cal_slice_t *s, const cal_gap_t *g, const uint8_t *last) {
    const uint8_t *best = NULL;
    uint32_t i;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (s->ev[i].used && comes_next(g, s->ev[i].core.id, last, best)) best = s->ev[i].core.id;
    }
    return best;
}

static const uint8_t *next_series_inside(const cal_slice_t *s, const cal_gap_t *g, const uint8_t *last) {
    const uint8_t *best = NULL;
    uint32_t i;
    for (i = 0; i < CAL_SERIES_CAP; i++) {
        const uint8_t *id = s->series[i].id;
        if (!cal_id_is_zero(id) && comes_next(g, id, last, best)) best = id;
    }
    return best;
}

static const uint8_t *next_inside(const cal_slice_t *s, const cal_gap_t *g, const uint8_t *last, bool series) {
    return series ? next_series_inside(s, g, last) : next_event_inside(s, g, last);
}

static void remove_inside(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out, bool series) {
    cal_gap_t g;
    const uint8_t *last = NULL;
    uint32_t k;
    if (!ev_get(cmd, cal_row(series ? CAL_DROP_SERIES_GAP : CAL_DROP_EVENT_GAP), &g, sizeof g)) return;
    if (gap_is_malformed(&g)) {
        cal_reject(out, cmd, g.after, CAL_REJECT_BAD_TEXT);
        return;
    }
    for (k = 0; k < CAL_GAP_REMOVES_MAX; k++) {
        const uint8_t *id = next_inside(s, &g, last, series);
        if (id == NULL) return;
        cal_emit_reply(out, cmd, series ? CAL_SERIES_REMOVED : CAL_EVENT_REMOVED, id, CLUB_ID_BYTES);
        last = id;
    }
}

void cal_react_event_gap(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    remove_inside(s, cmd, out, false);
}

void cal_react_series_gap(const cal_slice_t *s, const ev_t *cmd, rx_emit_t *out) {
    remove_inside(s, cmd, out, true);
}
