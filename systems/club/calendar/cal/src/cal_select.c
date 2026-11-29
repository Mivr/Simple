#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/calendar/cal/src/cal_internal.h"

typedef struct {
    int64_t from_utc;
    int64_t to_utc;
} night_span_t;

const cal_entry_t *cal_event(const cal_slice_t *s, const uint8_t id[16]) {
    uint32_t at;
    if (s == NULL || id == NULL) return NULL;
    at = cal_find(s, id);
    return at == CAL_NOT_FOUND ? NULL : &s->ev[at];
}

static int32_t last_night(const cal_event_core_t *c, int32_t first) {
    if (c->end_utc <= c->start_utc) return first;
    return eutime_night(c->end_utc - 1, CLUB_UTC_OFFSET_S);
}

static night_span_t night_span_of(const cal_event_core_t *c) {
    int32_t first = eutime_night(c->start_utc, CLUB_UTC_OFFSET_S);
    night_span_t span;
    span.from_utc = eutime_night_start_utc(first, CLUB_UTC_OFFSET_S);
    span.to_utc = eutime_night_start_utc(last_night(c, first) + 1, CLUB_UTC_OFFSET_S);
    return span;
}

static bool overlaps(const cal_entry_t *x, int64_t from_utc, int64_t to_utc) {
    night_span_t span;
    if (!cal_has_core(x)) return false;
    span = night_span_of(&x->core);
    return span.from_utc < to_utc && span.to_utc > from_utc;
}

size_t cal_events_between(const cal_slice_t *s, int64_t from_utc, int64_t to_utc, const cal_entry_t **out, size_t cap) {
    size_t n = 0;
    uint32_t i;
    if (s == NULL || out == NULL || cap == 0 || from_utc >= to_utc) return 0;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (overlaps(&s->ev[i], from_utc, to_utc)) n = cal_insert_by_start(&s->ev[i], out, n, cap);
    }
    return n;
}

size_t cal_events_on_night(const cal_slice_t *s, int32_t night, const cal_entry_t **out, size_t cap) {
    int32_t next = night < INT32_MAX ? night + 1 : night;
    int64_t from_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    return cal_events_between(s, from_utc, eutime_night_start_utc(next, CLUB_UTC_OFFSET_S), out, cap);
}

int32_t cal_event_night(const cal_entry_t *e) {
    if (e == NULL || !cal_has_core(e)) return INT32_MIN;
    return eutime_night(e->core.start_utc, CLUB_UTC_OFFSET_S);
}

bool cal_event_series(const cal_slice_t *s, const uint8_t id[16], uint8_t series[16]) {
    const cal_entry_t *x = cal_event(s, id);
    if (series == NULL) return false;
    if (x == NULL || cal_id_is_zero(x->series)) {
        memset(series, 0, CLUB_ID_BYTES);
        return false;
    }
    memcpy(series, x->series, CLUB_ID_BYTES);
    return true;
}
