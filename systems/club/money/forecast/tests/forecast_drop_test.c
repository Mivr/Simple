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
static ev_t g_out[4];

static void reset_with_one_night(void) {
    forecast_t stored = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    memset(&g_slice, 0, sizeof g_slice);
    memset(g_out, 0, sizeof g_out);
    fixture_fold_set(&g_slice, &stored);
}

static unsigned react_drop(int32_t night, uint32_t reserved) {
    forecast_night_id_t drop = {night, reserved};
    ev_t command = fixture_event(FORECAST_DROP, &drop, sizeof drop);
    return fixture_react(&g_slice, &command, g_out, 4);
}

static void expect_refused(ctest_t *t, int32_t night, uint32_t reserved, uint8_t reason) {
    forecast_rejected_t refusal;
    CHECK_EQ_U64(t, react_drop(night, reserved), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_REJECTED);
    refusal = fixture_refusal(&g_out[0]);
    CHECK_EQ_U64(t, refusal.reason, reason);
    CHECK_EQ_U64(t, refusal.command, FORECAST_DROP);
    CHECK_EQ_I64(t, refusal.night, night);
}

static void t_drop_of_a_known_night_emits_cleared(ctest_t *t) {
    forecast_night_id_t cleared = {0, 1};
    ev_t command = fixture_drop(FIXTURE_NIGHT);
    reset_with_one_night();
    command.h.corr = 12;
    command.h.mono_ms = 340;
    CHECK_EQ_U64(t, fixture_react(&g_slice, &command, g_out, 4), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_CLEARED);
    CHECK_EQ_U64(t, g_out[0].h.corr, 12);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, 340);
    CHECK(t, ev_get(&g_out[0], fixture_row(FORECAST_CLEARED), &cleared, sizeof cleared));
    CHECK_EQ_I64(t, cleared.night, FIXTURE_NIGHT);
    CHECK_EQ_U64(t, cleared.reserved, 0);
}

static void t_drop_of_an_unknown_night_emits_nothing(ctest_t *t) {
    reset_with_one_night();
    CHECK_EQ_U64(t, react_drop(FIXTURE_NIGHT + 1, 0), 0);
    CHECK_EQ_U64(t, react_drop(FIXTURE_NIGHT - 1, 0), 0);
}

static void t_reserved_not_zero_is_a_bad_field(ctest_t *t) {
    reset_with_one_night();
    expect_refused(t, FIXTURE_NIGHT, 1, FORECAST_REJECT_BAD_FIELD);
    expect_refused(t, FORECAST_NIGHT_MAX + 1, 0x80000000u, FORECAST_REJECT_BAD_FIELD);
}

static void t_night_outside_2000_to_2099_is_a_bad_night(ctest_t *t) {
    reset_with_one_night();
    expect_refused(t, FORECAST_NIGHT_MIN - 1, 0, FORECAST_REJECT_BAD_NIGHT);
    expect_refused(t, FORECAST_NIGHT_MAX + 1, 0, FORECAST_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, react_drop(FORECAST_NIGHT_MIN, 0), 0);
    CHECK_EQ_U64(t, react_drop(FORECAST_NIGHT_MAX, 0), 0);
}

static void t_dropped_night_can_be_set_again(ctest_t *t) {
    forecast_t again = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC - 50);
    ev_t drop = fixture_drop(FIXTURE_NIGHT);
    ev_t put = fixture_put(&again);
    reset_with_one_night();
    CHECK_EQ_U64(t, fixture_submit(&g_slice, &drop, g_out), 1);
    CHECK(t, forecast_night(&g_slice, FIXTURE_NIGHT) == NULL);
    CHECK_EQ_U64(t, fixture_submit(&g_slice, &put, g_out), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_SET);
    CHECK_EQ_I64(t, forecast_night(&g_slice, FIXTURE_NIGHT)->made_utc, FIXTURE_MADE_UTC - 50);
}

static void t_facts_and_unknown_types_are_not_answered(ctest_t *t) {
    forecast_t record = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED + 1, FIXTURE_MADE_UTC + 1);
    forecast_night_id_t night = {FIXTURE_NIGHT, 0};
    ev_t set = fixture_event(FORECAST_SET, &record, sizeof record);
    ev_t cleared = fixture_event(FORECAST_CLEARED, &night, sizeof night);
    ev_t unknown = cleared;
    reset_with_one_night();
    unknown.h.type = FORECAST_DROP + 1;
    CHECK_EQ_U64(t, fixture_react(&g_slice, &set, g_out, 4), 0);
    CHECK_EQ_U64(t, fixture_react(&g_slice, &cleared, g_out, 4), 0);
    CHECK_EQ_U64(t, fixture_react(&g_slice, &unknown, g_out, 4), 0);
}

static void t_commands_of_another_version_are_not_answered(ctest_t *t) {
    forecast_t record = fixture_forecast(FORECAST_NIGHT_MIN - 1, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    ev_t put = fixture_put(&record);
    ev_t drop = fixture_drop(FIXTURE_NIGHT);
    reset_with_one_night();
    put.h.ver = 2;
    drop.h.ver = 0;
    CHECK_EQ_U64(t, fixture_react(&g_slice, &put, g_out, 4), 0);
    CHECK_EQ_U64(t, fixture_react(&g_slice, &drop, g_out, 4), 0);
}

static void t_null_arguments_are_not_answered(ctest_t *t) {
    ev_t drop = fixture_drop(FIXTURE_NIGHT);
    const void *no_slice[1] = {NULL};
    const void *slices[1];
    rx_emit_t emit = {g_out, 0, 4};
    reset_with_one_night();
    slices[0] = &g_slice;
    forecast_react(NULL, &drop, &emit);
    forecast_react(no_slice, &drop, &emit);
    forecast_react(slices, NULL, &emit);
    forecast_react(slices, &drop, NULL);
    CHECK_EQ_U64(t, emit.n, 0);
}

static void t_answer_without_room_sets_the_overflow_mark(ctest_t *t) {
    ev_t drop = fixture_drop(FIXTURE_NIGHT);
    const void *slices[1];
    rx_emit_t no_buffer = {NULL, 0, 1};
    reset_with_one_night();
    slices[0] = &g_slice;
    CHECK_EQ_U64(t, fixture_react(&g_slice, &drop, g_out, 0), 1);
    forecast_react(slices, &drop, &no_buffer);
    CHECK_EQ_U64(t, no_buffer.n, 2);
}

CTEST_SUITE("forecast_drop",
    {"drop_of_a_known_night_emits_cleared", t_drop_of_a_known_night_emits_cleared},
    {"drop_of_an_unknown_night_emits_nothing", t_drop_of_an_unknown_night_emits_nothing},
    {"reserved_not_zero_is_a_bad_field", t_reserved_not_zero_is_a_bad_field},
    {"night_outside_2000_to_2099_is_a_bad_night", t_night_outside_2000_to_2099_is_a_bad_night},
    {"dropped_night_can_be_set_again", t_dropped_night_can_be_set_again},
    {"facts_and_unknown_types_are_not_answered", t_facts_and_unknown_types_are_not_answered},
    {"commands_of_another_version_are_not_answered", t_commands_of_another_version_are_not_answered},
    {"null_arguments_are_not_answered", t_null_arguments_are_not_answered},
    {"answer_without_room_sets_the_overflow_mark", t_answer_without_room_sets_the_overflow_mark})
