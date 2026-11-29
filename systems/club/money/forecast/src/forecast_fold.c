#include <string.h>

#include "systems/club/money/forecast/src/forecast_internal.h"

static void count_rejected(forecast_slice_t *s) {
    if (s->n_rejected < UINT32_MAX) s->n_rejected++;
}

static void insert_at(forecast_slice_t *s, uint32_t at, const forecast_t *record) {
    uint32_t stored = forecast_stored(s);
    memmove(&s->nights[at + 1u], &s->nights[at], (size_t)(stored - at) * sizeof s->nights[0]);
    s->nights[at] = *record;
    s->n_nights = stored + 1u;
}

static void remove_at(forecast_slice_t *s, uint32_t at) {
    uint32_t stored = forecast_stored(s);
    memmove(&s->nights[at], &s->nights[at + 1u], (size_t)(stored - at - 1u) * sizeof s->nights[0]);
    memset(&s->nights[stored - 1u], 0, sizeof s->nights[0]);
    s->n_nights = stored - 1u;
}

static bool stored_at(const forecast_slice_t *s, uint32_t at, int32_t night) {
    return at < forecast_stored(s) && s->nights[at].night == night;
}

static void fold_set(forecast_slice_t *s, const ev_t *e) {
    forecast_t record;
    uint32_t at;
    if (!ev_get(e, forecast_row(FORECAST_SET), &record, sizeof record)) return;
    at = forecast_lower_bound(s, record.night);
    if (stored_at(s, at, record.night)) {
        s->nights[at] = record;
    } else if (forecast_full(s)) {
        count_rejected(s);
    } else {
        insert_at(s, at, &record);
    }
}

static void fold_cleared(forecast_slice_t *s, const ev_t *e) {
    forecast_night_id_t cleared;
    uint32_t at;
    if (!ev_get(e, forecast_row(FORECAST_CLEARED), &cleared, sizeof cleared)) return;
    at = forecast_lower_bound(s, cleared.night);
    if (stored_at(s, at, cleared.night)) remove_at(s, at);
}

static void fold_rejected(forecast_slice_t *s, const ev_t *e) {
    forecast_rejected_t refusal;
    if (ev_get(e, forecast_row(FORECAST_REJECTED), &refusal, sizeof refusal)) count_rejected(s);
}

void forecast_fold(void *slice, const ev_t *e) {
    forecast_slice_t *s = slice;
    if (s == NULL || e == NULL) return;
    switch (e->h.type) {
    case FORECAST_SET: fold_set(s, e); break;
    case FORECAST_CLEARED: fold_cleared(s, e); break;
    case FORECAST_REJECTED: fold_rejected(s, e); break;
    default: break;
    }
}
