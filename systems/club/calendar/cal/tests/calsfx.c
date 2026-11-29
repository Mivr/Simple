#include <string.h>

#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
unsigned cfx_react(const cal_slice_t *s, const ev_t *cmd, ev_t *out, uint8_t cap);

enum { SERIES_ID_MARK = 0x5E };

void csx_series_id(uint8_t *id, unsigned n) {
    memset(id, 0, 16);
    if (n == 0) return;
    id[0] = SERIES_ID_MARK;
    id[14] = (uint8_t)(n >> 8);
    id[15] = (uint8_t)n;
}

cal_series_t csx_series(unsigned n, const char *name) {
    cal_series_t x;
    size_t len = strlen(name);
    memset(&x, 0, sizeof x);
    csx_series_id(x.id, n);
    memcpy(x.name, name, len < sizeof x.name ? len : sizeof x.name);
    return x;
}

cal_event_series_t csx_event_series(unsigned event, unsigned series) {
    cal_event_series_t x;
    cfx_id(x.id, event);
    csx_series_id(x.series, series);
    return x;
}

cal_gap_t csx_gap(const uint8_t *after, const uint8_t *before, uint8_t bounds) {
    cal_gap_t g;
    memset(&g, 0, sizeof g);
    if (after != NULL) memcpy(g.after, after, sizeof g.after);
    if (before != NULL) memcpy(g.before, before, sizeof g.before);
    g.bounds = bounds;
    return g;
}

cal_gap_t csx_event_gap(unsigned after, unsigned before, uint8_t bounds) {
    uint8_t a[16], b[16];
    cfx_id(a, after);
    cfx_id(b, before);
    return csx_gap(a, b, bounds);
}

cal_gap_t csx_series_gap(unsigned after, unsigned before, uint8_t bounds) {
    uint8_t a[16], b[16];
    csx_series_id(a, after);
    csx_series_id(b, before);
    return csx_gap(a, b, bounds);
}

unsigned csx_run(cal_slice_t *s, const ev_t *cmd, ev_t *out) {
    unsigned n = cfx_react(s, cmd, out, CAL_GAP_REMOVES_MAX), i;
    for (i = 0; i < n && i < CAL_GAP_REMOVES_MAX; i++) cal_fold(s, &out[i]);
    return n;
}

unsigned csx_send(cal_slice_t *s, uint16_t type, const void *payload, size_t n, ev_t *out) {
    ev_t cmd = cfx_ev(type, payload, n);
    return csx_run(s, &cmd, out);
}

void csx_fold(cal_slice_t *s, uint16_t type, const void *payload, size_t n) {
    ev_t e = cfx_ev(type, payload, n);
    cal_fold(s, &e);
}

uint64_t csx_hash(uint64_t h, const void *p, size_t n) {
    const uint8_t *b = p;
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= b[i];
        h *= 0x100000001B3ull;
    }
    return h;
}

unsigned csx_removed_number(const ev_t *e) {
    return ((unsigned)e->p.b[14] << 8) | e->p.b[15];
}
