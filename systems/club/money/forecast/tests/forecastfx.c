#include <string.h>

#include "systems/club/money/forecast/forecast.h"

enum { FIXTURE_NIGHT = 20800, FIXTURE_MADE_UTC = 1790000000, FIXTURE_EXPECTED = 123450 };

forecast_t fixture_forecast(int32_t night, int64_t expected_cents, int64_t made_utc);
forecast_t fixture_every_part(int32_t night, int64_t made_utc);
const ev_type_t *fixture_row(uint16_t type);
ev_t fixture_event(uint16_t type, const void *payload, size_t bytes);
ev_t fixture_put(const forecast_t *put);
ev_t fixture_drop(int32_t night);
unsigned fixture_react(const forecast_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap);
unsigned fixture_submit(forecast_slice_t *slice, const ev_t *command, ev_t *out);
forecast_rejected_t fixture_refusal(const ev_t *fact);
uint8_t fixture_reason(const ev_t *fact);
void fixture_fold_set(forecast_slice_t *slice, const forecast_t *record);
void fixture_fill(forecast_slice_t *slice, uint32_t nights, int32_t first_night);

forecast_t fixture_forecast(int32_t night, int64_t expected_cents, int64_t made_utc) {
    forecast_t record;
    memset(&record, 0, sizeof record);
    record.night = night;
    record.source = FORECAST_SOURCE_IMPORT;
    record.made_utc = made_utc;
    record.expected_cents = expected_cents;
    return record;
}

forecast_t fixture_every_part(int32_t night, int64_t made_utc) {
    forecast_t record = fixture_forecast(night, 150000, made_utc);
    record.has = FORECAST_HAS_LOW | FORECAST_HAS_HIGH | FORECAST_HAS_BAR | FORECAST_HAS_DOOR;
    record.source = FORECAST_SOURCE_HAND;
    record.low_cents = 120000;
    record.high_cents = 180000;
    record.bar_cents = 110000;
    record.door_cents = 40000;
    return record;
}

const ev_type_t *fixture_row(uint16_t type) {
    size_t row;
    for (row = 0; row < forecast_n_types; row++) {
        if (forecast_types[row].id == type) return &forecast_types[row];
    }
    return NULL;
}

ev_t fixture_event(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, fixture_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    return event;
}

ev_t fixture_put(const forecast_t *put) {
    return fixture_event(FORECAST_PUT, put, sizeof *put);
}

ev_t fixture_drop(int32_t night) {
    forecast_night_id_t drop = {night, 0};
    return fixture_event(FORECAST_DROP, &drop, sizeof drop);
}

unsigned fixture_react(const forecast_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap) {
    const void *slices[1];
    rx_emit_t emit;
    slices[0] = slice;
    emit.ev = out;
    emit.n = 0;
    emit.cap = cap;
    forecast_react(slices, command, &emit);
    return emit.n;
}

unsigned fixture_submit(forecast_slice_t *slice, const ev_t *command, ev_t *out) {
    unsigned produced = fixture_react(slice, command, out, 1);
    if (produced == 1) forecast_fold(slice, &out[0]);
    return produced;
}

forecast_rejected_t fixture_refusal(const ev_t *fact) {
    forecast_rejected_t refusal;
    memset(&refusal, 0, sizeof refusal);
    if (!ev_get(fact, fixture_row(FORECAST_REJECTED), &refusal, sizeof refusal)) memset(&refusal, 0xFF, sizeof refusal);
    return refusal;
}

uint8_t fixture_reason(const ev_t *fact) {
    return fixture_refusal(fact).reason;
}

void fixture_fold_set(forecast_slice_t *slice, const forecast_t *record) {
    ev_t fact = fixture_event(FORECAST_SET, record, sizeof *record);
    forecast_fold(slice, &fact);
}

void fixture_fill(forecast_slice_t *slice, uint32_t nights, int32_t first_night) {
    uint32_t added;
    for (added = 0; added < nights; added++) {
        forecast_t record = fixture_forecast(first_night + (int32_t)added, 50000 + (int64_t)added, FIXTURE_MADE_UTC);
        fixture_fold_set(slice, &record);
    }
}
