#include <string.h>

#include "systems/club/money/forecast/src/forecast_internal.h"

static void mark_overflow(rx_emit_t *out) {
    if (out->n <= out->cap && out->cap < UINT8_MAX) out->n = (uint8_t)(out->cap + 1u);
}

static void emit_fact(rx_emit_t *out, const ev_t *command, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, forecast_row(type), payload, bytes)) return;
    fact.h.corr = command->h.corr;
    fact.h.mono_ms = command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
        return;
    }
    mark_overflow(out);
}

static void reject(rx_emit_t *out, const ev_t *command, int32_t night, uint8_t reason) {
    forecast_rejected_t refusal;
    memset(&refusal, 0, sizeof refusal);
    refusal.night = night;
    refusal.command = command->h.type;
    refusal.reason = reason;
    emit_fact(out, command, FORECAST_REJECTED, &refusal, sizeof refusal);
}

static uint8_t stored_problem(const forecast_slice_t *s, const forecast_t *put, const forecast_t *stored) {
    if (stored != NULL && stored->made_utc > put->made_utc) return FORECAST_REJECT_OLDER;
    if (stored == NULL && forecast_full(s)) return FORECAST_REJECT_FULL;
    return FORECAST_VALID;
}

static bool same_figures_and_source(const forecast_t *stored, const forecast_t *put) {
    forecast_t at_stored_time = *put;
    at_stored_time.made_utc = stored->made_utc;
    return memcmp(stored, &at_stored_time, sizeof at_stored_time) == 0;
}

static void react_put(const forecast_slice_t *s, const ev_t *command, rx_emit_t *out) {
    forecast_t put;
    const forecast_t *stored;
    uint8_t problem;
    if (!ev_get(command, forecast_row(FORECAST_PUT), &put, sizeof put)) return;
    problem = forecast_put_problem(&put);
    stored = forecast_night(s, put.night);
    if (problem == FORECAST_VALID) problem = stored_problem(s, &put, stored);
    if (problem != FORECAST_VALID) {
        reject(out, command, put.night, problem);
        return;
    }
    if (stored != NULL && same_figures_and_source(stored, &put)) return;
    emit_fact(out, command, FORECAST_SET, &put, sizeof put);
}

static void react_drop(const forecast_slice_t *s, const ev_t *command, rx_emit_t *out) {
    forecast_night_id_t drop;
    uint8_t problem;
    if (!ev_get(command, forecast_row(FORECAST_DROP), &drop, sizeof drop)) return;
    problem = forecast_drop_problem(&drop);
    if (problem != FORECAST_VALID) {
        reject(out, command, drop.night, problem);
        return;
    }
    if (forecast_night(s, drop.night) == NULL) return;
    emit_fact(out, command, FORECAST_CLEARED, &drop, sizeof drop);
}

void forecast_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const forecast_slice_t *s;
    if (slices == NULL || slices[0] == NULL || e == NULL || out == NULL) return;
    s = slices[0];
    switch (e->h.type) {
    case FORECAST_PUT: react_put(s, e, out); break;
    case FORECAST_DROP: react_drop(s, e, out); break;
    default: break;
    }
}
