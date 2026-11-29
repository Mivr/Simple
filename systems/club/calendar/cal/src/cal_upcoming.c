#include "systems/club/calendar/cal/src/cal_internal.h"

static bool brand_takes_part(const cal_event_core_t *c, uint8_t brand) {
    if (brand == 0 || c->brand == brand) return true;
    return brand <= CAL_BRANDS_CAP && ((c->extra_brands >> (brand - 1u)) & 1u) != 0;
}

static bool is_listed(const cal_entry_t *x, int64_t now_utc, uint8_t brand) {
    return x->used && x->core.status == CAL_STATUS_PUBLISHED && x->core.end_utc >= now_utc &&
           brand_takes_part(&x->core, brand);
}

size_t cal_upcoming(const cal_slice_t *s, int64_t now_utc, uint8_t brand, const cal_entry_t **out, size_t cap) {
    size_t n = 0;
    uint32_t i;
    if (s == NULL || out == NULL || cap == 0) return 0;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (is_listed(&s->ev[i], now_utc, brand)) n = cal_insert_by_start(&s->ev[i], out, n, cap);
    }
    return n;
}
