#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/forecast/src/forecast_glue.h"

static void refuse(ev_out *out, const money_forecast_put *event, uint8_t reason) {
    forecast_result result = {.outcome = MONEY_OUTCOME_REFUSED, .reason = reason, .night = event->night};
    if (!forecast_emit_rejected(out, event->night, reason)) return;
    (void)forecast_emit_answered(out, &event->call, &result);
}

static void store(ev_out *out, const money_forecast_put *event, const forecast_record *stored,
                  const forecast_record *candidate) {
    forecast_result result = {.outcome = MONEY_OUTCOME_CHANGED, .night = event->night, .replaced = stored};
    if (!forecast_emit_set(out, candidate)) return;
    (void)forecast_emit_answered(out, &event->call, &result);
}

static void decide(ev_out *out, const forecast_nights *nights, const money_forecast_put *event, int64_t made_utc) {
    const forecast_record *stored = forecast_find(nights, event->night);
    forecast_record candidate = forecast_candidate(event, made_utc);
    forecast_result unchanged = {.outcome = MONEY_OUTCOME_UNCHANGED, .night = event->night};
    uint8_t problem = forecast_stored_problem(nights, stored, made_utc);
    if (problem != FORECAST_VALID) {
        refuse(out, event, problem);
    } else if (stored != NULL && forecast_same_figures(stored, &candidate)) {
        (void)forecast_emit_answered(out, &event->call, &unchanged);
    } else {
        store(out, event, stored, &candidate);
    }
}

void forecast_on_put(const ev_view *view, const ev_head *head, const money_forecast_put *event, ev_out *out) {
    const forecast_nights *nights = forecast_read_nights(view);
    int64_t made_utc = forecast_seconds(head);
    uint8_t problem;
    if (nights == NULL || !forecast_call_holds(&event->call)) return;
    problem = forecast_put_problem(event, made_utc);
    if (problem != FORECAST_VALID) {
        refuse(out, event, problem);
        return;
    }
    decide(out, nights, event, made_utc);
}
