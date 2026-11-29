#include <string.h>

#include "systems/club/calendar/cal/cal.h"

enum { STATUS_PUBLISHED = 1 };

static bool brand_takes_part(const cal_event_core_t *c, uint8_t brand) {
    if (brand == 0 || c->brand == brand) return true;
    return brand <= CAL_BRANDS_CAP && ((c->extra_brands >> (brand - 1u)) & 1u) != 0;
}

static bool is_listed(const cal_entry_t *x, int64_t now_utc, uint8_t brand) {
    return x->used && x->core.status == STATUS_PUBLISHED && x->core.end_utc >= now_utc &&
           brand_takes_part(&x->core, brand);
}

static bool comes_before(const cal_entry_t *a, const cal_entry_t *b) {
    if (a->core.start_utc != b->core.start_utc) return a->core.start_utc < b->core.start_utc;
    return memcmp(a->core.id, b->core.id, sizeof a->core.id) < 0;
}

static size_t insert_sorted(const cal_entry_t *x, const cal_entry_t **out, size_t n, size_t cap) {
    size_t at;
    if (n == cap && !comes_before(x, out[n - 1u])) return n;
    at = n < cap ? n++ : n - 1u;
    while (at > 0 && comes_before(x, out[at - 1u])) {
        out[at] = out[at - 1u];
        at--;
    }
    out[at] = x;
    return n;
}

size_t cal_upcoming(const cal_slice_t *s, int64_t now_utc, uint8_t brand, const cal_entry_t **out, size_t cap) {
    size_t n = 0;
    uint32_t i;
    if (s == NULL || out == NULL || cap == 0) return 0;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (is_listed(&s->ev[i], now_utc, brand)) n = insert_sorted(&s->ev[i], out, n, cap);
    }
    return n;
}
