#include <string.h>

#include "systems/club/calendar/cal/src/cal_internal.h"

const cal_series_t *cal_series(const cal_slice_t *s, const uint8_t series[16]) {
    uint32_t at;
    if (s == NULL || series == NULL) return NULL;
    at = cal_find_series(s, series);
    return at == CAL_SERIES_NOT_FOUND ? NULL : &s->series[at];
}

core_str_t cal_series_name(const cal_slice_t *s, const uint8_t series[16]) {
    const cal_series_t *x = cal_series(s, series);
    core_str_t name = {NULL, 0};
    const char *nul;
    if (x == NULL) return name;
    nul = memchr(x->name, 0, sizeof x->name);
    name.ptr = x->name;
    name.len = nul == NULL ? sizeof x->name : (size_t)(nul - x->name);
    return name;
}

static bool series_comes_before(const cal_series_t *a, const cal_series_t *b) {
    int by_name = memcmp(a->name, b->name, sizeof a->name);
    if (by_name != 0) return by_name < 0;
    return memcmp(a->id, b->id, sizeof a->id) < 0;
}

static size_t insert_by_name(const cal_series_t *x, const cal_series_t **out, size_t n, size_t cap) {
    size_t at;
    if (n == cap && !series_comes_before(x, out[n - 1u])) return n;
    at = n < cap ? n++ : n - 1u;
    while (at > 0 && series_comes_before(x, out[at - 1u])) {
        out[at] = out[at - 1u];
        at--;
    }
    out[at] = x;
    return n;
}

size_t cal_series_list(const cal_slice_t *s, const cal_series_t **out, size_t cap) {
    size_t n = 0;
    uint32_t i;
    if (s == NULL || out == NULL || cap == 0) return 0;
    for (i = 0; i < CAL_SERIES_CAP; i++) {
        if (!cal_id_is_zero(s->series[i].id)) n = insert_by_name(&s->series[i], out, n, cap);
    }
    return n;
}

static bool is_upcoming_in(const cal_entry_t *x, const uint8_t *series, int64_t now_utc) {
    return cal_has_core(x) && x->core.status == CAL_STATUS_PUBLISHED && x->core.end_utc >= now_utc &&
           memcmp(x->series, series, sizeof x->series) == 0;
}

size_t cal_series_upcoming(const cal_slice_t *s, const uint8_t series[16], int64_t now_utc) {
    size_t n = 0;
    uint32_t i;
    if (s == NULL || series == NULL || cal_id_is_zero(series)) return 0;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (is_upcoming_in(&s->ev[i], series, now_utc)) n++;
    }
    return n;
}
