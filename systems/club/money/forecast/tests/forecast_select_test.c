#include <string.h>

#include "ctest/ctest.h"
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

static forecast_slice_t g_slice;

static void fill_every_other_night(uint32_t nights) {
    uint32_t added;
    memset(&g_slice, 0, sizeof g_slice);
    for (added = 0; added < nights; added++) {
        forecast_t record = fixture_forecast(FIXTURE_NIGHT + 2 * (int32_t)added, 7000 + added, FIXTURE_MADE_UTC);
        fixture_fold_set(&g_slice, &record);
    }
}

static void t_night_finds_every_stored_record(ctest_t *t) {
    uint32_t at;
    unsigned found = 0;
    fill_every_other_night(9);
    for (at = 0; at < 9; at++) {
        const forecast_t *record = forecast_night(&g_slice, FIXTURE_NIGHT + 2 * (int32_t)at);
        if (record != NULL && record == &g_slice.nights[at] && record->expected_cents == 7000 + at) found++;
    }
    CHECK_EQ_U64(t, found, 9);
}

static void t_night_without_forecast_is_null(ctest_t *t) {
    fill_every_other_night(5);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT - 1) == NULL);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT + 1) == NULL);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT + 7) == NULL);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT + 9) == NULL);
    CHECK(t, forecast_night(&g_slice, 0) == NULL);
}

static void t_empty_slice_has_no_night(ctest_t *t) {
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT) == NULL);
    CHECK(t, forecast_night(&g_slice, 0) == NULL);
}

static void t_null_slice_has_no_night_and_is_not_full(ctest_t *t) {
    CHECK(t, forecast_night(NULL, FIXTURE_NIGHT) == NULL);
    CHECK(t, !forecast_full(NULL));
}

static void t_full_only_at_the_capacity(ctest_t *t) {
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(t, !forecast_full(&g_slice));
    fixture_fill(&g_slice, FORECAST_NIGHTS_CAP - 1, FIXTURE_NIGHT);
    CHECK(t, !forecast_full(&g_slice));
    fixture_fill(&g_slice, 1, FIXTURE_NIGHT - 1);
    CHECK(t, forecast_full(&g_slice));
    CHECK_EQ_I64(t, forecast_night(&g_slice, FIXTURE_NIGHT - 1)->night, FIXTURE_NIGHT - 1);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT + FORECAST_NIGHTS_CAP - 2) != NULL);
}

CTEST_SUITE("forecast_select",
    {"night_finds_every_stored_record", t_night_finds_every_stored_record},
    {"night_without_forecast_is_null", t_night_without_forecast_is_null},
    {"empty_slice_has_no_night", t_empty_slice_has_no_night},
    {"null_slice_has_no_night_and_is_not_full", t_null_slice_has_no_night_and_is_not_full},
    {"full_only_at_the_capacity", t_full_only_at_the_capacity})
