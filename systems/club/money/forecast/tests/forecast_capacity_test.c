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

static forecast_slice_t g_slice, g_before;
static ev_t g_out[2];

static void fill(uint32_t nights) {
    memset(&g_slice, 0, sizeof g_slice);
    fixture_fill(&g_slice, nights, FIXTURE_NIGHT);
}

static unsigned submit_put(const forecast_t *put) {
    ev_t command = fixture_put(put);
    return fixture_submit(&g_slice, &command, g_out);
}

static int32_t past_the_last(void) {
    return FIXTURE_NIGHT + FORECAST_NIGHTS_CAP;
}

static void t_last_free_slot_is_accepted(ctest_t *t) {
    forecast_t put = fixture_forecast(past_the_last(), FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    fill(FORECAST_NIGHTS_CAP - 1);
    CHECK(t, !forecast_full(&g_slice));
    CHECK_EQ_U64(t, submit_put(&put), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_SET);
    CHECK_EQ_U64(t, g_slice.n_nights, FORECAST_NIGHTS_CAP);
    CHECK(t, forecast_full(&g_slice));
    CHECK_EQ_I64(t, g_slice.nights[FORECAST_NIGHTS_CAP - 1].night, past_the_last());
}

static void t_new_night_when_full_is_refused_full_and_counted(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT - 1, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    fill(FORECAST_NIGHTS_CAP);
    g_before = g_slice;
    CHECK_EQ_U64(t, submit_put(&put), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_REJECTED);
    CHECK_EQ_U64(t, fixture_reason(&g_out[0]), FORECAST_REJECT_FULL);
    CHECK_EQ_U64(t, g_slice.n_rejected, 1);
    CHECK_EQ_MEM(t, g_slice.nights, sizeof g_slice.nights, g_before.nights, sizeof g_before.nights);
    CHECK_EQ_U64(t, g_slice.n_nights, FORECAST_NIGHTS_CAP);
}

static void t_replace_is_accepted_when_full(ctest_t *t) {
    forecast_t put = fixture_every_part(FIXTURE_NIGHT + 500, FIXTURE_MADE_UTC + 1);
    fill(FORECAST_NIGHTS_CAP);
    CHECK_EQ_U64(t, submit_put(&put), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_SET);
    CHECK_EQ_MEM(t, forecast_night(&g_slice, FIXTURE_NIGHT + 500), sizeof put, &put, sizeof put);
    CHECK_EQ_U64(t, g_slice.n_nights, FORECAST_NIGHTS_CAP);
}

static void t_older_beats_full_for_a_stored_night(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT + 3, FIXTURE_EXPECTED, FIXTURE_MADE_UTC - 1);
    fill(FORECAST_NIGHTS_CAP);
    CHECK_EQ_U64(t, submit_put(&put), 1);
    CHECK_EQ_U64(t, fixture_reason(&g_out[0]), FORECAST_REJECT_OLDER);
}

static void t_drop_when_full_frees_a_slot(ctest_t *t) {
    forecast_t put = fixture_forecast(past_the_last(), FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    ev_t drop = fixture_drop(FIXTURE_NIGHT + 10);
    fill(FORECAST_NIGHTS_CAP);
    CHECK_EQ_U64(t, fixture_submit(&g_slice, &drop, g_out), 1);
    CHECK(t, !forecast_full(&g_slice));
    CHECK_EQ_U64(t, submit_put(&put), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_SET);
    CHECK(t, forecast_full(&g_slice));
}

static void t_set_fact_without_room_is_counted_not_stored(ctest_t *t) {
    forecast_t record = fixture_forecast(FIXTURE_NIGHT - 5, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    fill(FORECAST_NIGHTS_CAP);
    g_before = g_slice;
    fixture_fold_set(&g_slice, &record);
    CHECK_EQ_U64(t, g_slice.n_rejected, 1);
    CHECK_EQ_MEM(t, g_slice.nights, sizeof g_slice.nights, g_before.nights, sizeof g_before.nights);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT - 5) == NULL);
}

static bool ascending(const forecast_slice_t *slice) {
    uint32_t at;
    for (at = 1; at < slice->n_nights; at++) {
        if (slice->nights[at - 1].night >= slice->nights[at].night) return false;
    }
    return true;
}

static void t_filling_through_the_reactor_in_reverse_keeps_order(ctest_t *t) {
    uint32_t accepted = 0, step;
    memset(&g_slice, 0, sizeof g_slice);
    for (step = 0; step < FORECAST_NIGHTS_CAP; step++) {
        forecast_t put = fixture_forecast(past_the_last() - (int32_t)step, 1000 + step, FIXTURE_MADE_UTC);
        if (submit_put(&put) == 1 && g_out[0].h.type == FORECAST_SET) accepted++;
    }
    CHECK_EQ_U64(t, accepted, FORECAST_NIGHTS_CAP);
    CHECK(t, forecast_full(&g_slice));
    CHECK(t, ascending(&g_slice));
    CHECK_EQ_I64(t, g_slice.nights[0].night, FIXTURE_NIGHT + 1);
    CHECK_EQ_U64(t, g_slice.n_rejected, 0);
}

CTEST_SUITE("forecast_capacity",
    {"last_free_slot_is_accepted", t_last_free_slot_is_accepted},
    {"new_night_when_full_is_refused_full_and_counted", t_new_night_when_full_is_refused_full_and_counted},
    {"replace_is_accepted_when_full", t_replace_is_accepted_when_full},
    {"older_beats_full_for_a_stored_night", t_older_beats_full_for_a_stored_night},
    {"drop_when_full_frees_a_slot", t_drop_when_full_frees_a_slot},
    {"set_fact_without_room_is_counted_not_stored", t_set_fact_without_room_is_counted_not_stored},
    {"filling_through_the_reactor_in_reverse_keeps_order", t_filling_through_the_reactor_in_reverse_keeps_order})
