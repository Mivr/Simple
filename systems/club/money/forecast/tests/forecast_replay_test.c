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

enum { HISTORY_CAP = 64 };

static forecast_slice_t g_live, g_replayed;
static ev_t g_facts[HISTORY_CAP];
static unsigned g_n_facts;

static void record(const ev_t *command) {
    ev_t out[1];
    if (g_n_facts < HISTORY_CAP && fixture_submit(&g_live, command, out) == 1) g_facts[g_n_facts++] = out[0];
}

static void put(int32_t night, int64_t expected_cents, int64_t made_utc) {
    forecast_t record_to_put = fixture_forecast(night, expected_cents, made_utc);
    ev_t command = fixture_put(&record_to_put);
    record(&command);
}

static void drop(int32_t night) {
    ev_t command = fixture_drop(night);
    record(&command);
}

static void run_a_mixed_history(void) {
    forecast_t hand = fixture_every_part(FIXTURE_NIGHT + 3, FIXTURE_MADE_UTC + 900);
    ev_t hand_put = fixture_put(&hand);
    memset(&g_live, 0, sizeof g_live);
    g_n_facts = 0;
    put(FIXTURE_NIGHT + 5, 81000, FIXTURE_MADE_UTC);
    put(FIXTURE_NIGHT, 64000, FIXTURE_MADE_UTC);
    put(FIXTURE_NIGHT + 3, 72000, FIXTURE_MADE_UTC);
    record(&hand_put);
    put(FIXTURE_NIGHT + 3, 70000, FIXTURE_MADE_UTC);
    put(FIXTURE_NIGHT, 64000, FIXTURE_MADE_UTC);
    put(FIXTURE_NIGHT, 66000, FIXTURE_MADE_UTC);
    put(FORECAST_NIGHT_MAX + 1, 1000, FIXTURE_MADE_UTC);
    drop(FIXTURE_NIGHT + 5);
    drop(FIXTURE_NIGHT + 9);
    put(FIXTURE_NIGHT + 1, -5, FIXTURE_MADE_UTC);
    put(FIXTURE_NIGHT + 7, 55000, FIXTURE_MADE_UTC);
}

static void replay(void) {
    unsigned at;
    memset(&g_replayed, 0, sizeof g_replayed);
    for (at = 0; at < g_n_facts; at++) forecast_fold(&g_replayed, &g_facts[at]);
}

static void t_history_produces_the_expected_facts(ctest_t *t) {
    run_a_mixed_history();
    CHECK_EQ_U64(t, g_n_facts, 10);
    CHECK_EQ_U64(t, g_live.n_nights, 3);
    CHECK_EQ_U64(t, g_live.n_rejected, 3);
    CHECK_EQ_I64(t, forecast_night(&g_live, FIXTURE_NIGHT)->expected_cents, 66000);
    CHECK_EQ_I64(t, forecast_night(&g_live, FIXTURE_NIGHT + 3)->made_utc, FIXTURE_MADE_UTC + 900);
    CHECK(t, forecast_night(&g_live, FIXTURE_NIGHT + 5) == NULL);
}

static void t_replaying_the_facts_into_a_zeroed_slice_gives_the_same_bytes(ctest_t *t) {
    run_a_mixed_history();
    replay();
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_live, sizeof g_live);
}

static void t_only_facts_are_produced(ctest_t *t) {
    unsigned at, facts = 0;
    run_a_mixed_history();
    for (at = 0; at < g_n_facts; at++) {
        uint16_t type = g_facts[at].h.type;
        if (type == FORECAST_SET || type == FORECAST_CLEARED || type == FORECAST_REJECTED) facts++;
    }
    CHECK_EQ_U64(t, facts, g_n_facts);
}

CTEST_SUITE("forecast_replay",
    {"history_produces_the_expected_facts", t_history_produces_the_expected_facts},
    {"replaying_the_facts_into_a_zeroed_slice_gives_the_same_bytes",
     t_replaying_the_facts_into_a_zeroed_slice_gives_the_same_bytes},
    {"only_facts_are_produced", t_only_facts_are_produced})
