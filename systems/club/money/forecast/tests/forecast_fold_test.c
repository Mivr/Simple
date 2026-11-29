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

static forecast_slice_t g_slice, g_before, g_empty;

static void reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
    memset(&g_empty, 0, sizeof g_empty);
}

static void fold_cleared(int32_t night) {
    forecast_night_id_t cleared = {night, 0};
    ev_t fact = fixture_event(FORECAST_CLEARED, &cleared, sizeof cleared);
    forecast_fold(&g_slice, &fact);
}

static void fold_rejected(void) {
    forecast_rejected_t refusal = {FIXTURE_NIGHT, FORECAST_PUT, FORECAST_REJECT_BAD_AMOUNT, 0};
    ev_t fact = fixture_event(FORECAST_REJECTED, &refusal, sizeof refusal);
    forecast_fold(&g_slice, &fact);
}

static void t_set_inserts_into_an_empty_slice(ctest_t *t) {
    forecast_t record = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    reset();
    fixture_fold_set(&g_slice, &record);
    CHECK_EQ_U64(t, g_slice.n_nights, 1);
    CHECK_EQ_MEM(t, &g_slice.nights[0], sizeof record, &record, sizeof record);
    CHECK_EQ_U64(t, g_slice.n_rejected, 0);
}

static void t_sets_keep_nights_ascending(ctest_t *t) {
    forecast_t late = fixture_forecast(FIXTURE_NIGHT + 20, 30000, FIXTURE_MADE_UTC);
    forecast_t early = fixture_forecast(FIXTURE_NIGHT, 10000, FIXTURE_MADE_UTC);
    forecast_t middle = fixture_forecast(FIXTURE_NIGHT + 10, 20000, FIXTURE_MADE_UTC);
    reset();
    fixture_fold_set(&g_slice, &late);
    fixture_fold_set(&g_slice, &early);
    fixture_fold_set(&g_slice, &middle);
    CHECK_EQ_U64(t, g_slice.n_nights, 3);
    CHECK_EQ_I64(t, g_slice.nights[0].night, FIXTURE_NIGHT);
    CHECK_EQ_I64(t, g_slice.nights[1].night, FIXTURE_NIGHT + 10);
    CHECK_EQ_I64(t, g_slice.nights[2].night, FIXTURE_NIGHT + 20);
    CHECK_EQ_I64(t, g_slice.nights[1].expected_cents, 20000);
}

static void t_set_replaces_the_record_of_its_night(ctest_t *t) {
    forecast_t first = fixture_forecast(FIXTURE_NIGHT, 10000, FIXTURE_MADE_UTC);
    forecast_t second = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 60);
    reset();
    fixture_fold_set(&g_slice, &first);
    fixture_fold_set(&g_slice, &second);
    CHECK_EQ_U64(t, g_slice.n_nights, 1);
    CHECK_EQ_MEM(t, &g_slice.nights[0], sizeof second, &second, sizeof second);
}

static void t_same_set_twice_leaves_identical_bytes(ctest_t *t) {
    forecast_t record = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    forecast_t other = fixture_forecast(FIXTURE_NIGHT + 1, 9000, FIXTURE_MADE_UTC);
    reset();
    fixture_fold_set(&g_slice, &other);
    fixture_fold_set(&g_slice, &record);
    g_before = g_slice;
    fixture_fold_set(&g_slice, &record);
    CHECK_EQ_MEM(t, &g_slice, sizeof g_slice, &g_before, sizeof g_before);
}

static void t_cleared_removes_the_night_and_keeps_order(ctest_t *t) {
    reset();
    fixture_fill(&g_slice, 4, FIXTURE_NIGHT);
    fold_cleared(FIXTURE_NIGHT + 1);
    CHECK_EQ_U64(t, g_slice.n_nights, 3);
    CHECK_EQ_I64(t, g_slice.nights[0].night, FIXTURE_NIGHT);
    CHECK_EQ_I64(t, g_slice.nights[1].night, FIXTURE_NIGHT + 2);
    CHECK_EQ_I64(t, g_slice.nights[2].night, FIXTURE_NIGHT + 3);
    CHECK_EQ_I64(t, g_slice.nights[3].night, 0);
}

static void t_cleared_of_an_unknown_night_changes_nothing(ctest_t *t) {
    reset();
    fixture_fill(&g_slice, 3, FIXTURE_NIGHT);
    g_before = g_slice;
    fold_cleared(FIXTURE_NIGHT + 7);
    fold_cleared(FIXTURE_NIGHT - 1);
    CHECK_EQ_MEM(t, &g_slice, sizeof g_slice, &g_before, sizeof g_before);
}

static void t_clearing_every_night_gives_the_empty_slice(ctest_t *t) {
    reset();
    fixture_fill(&g_slice, 3, FIXTURE_NIGHT);
    fold_cleared(FIXTURE_NIGHT + 2);
    fold_cleared(FIXTURE_NIGHT);
    fold_cleared(FIXTURE_NIGHT + 1);
    CHECK_EQ_MEM(t, &g_slice, sizeof g_slice, &g_empty, sizeof g_empty);
}

static void t_rejected_counts_and_changes_no_night(ctest_t *t) {
    reset();
    fixture_fill(&g_slice, 2, FIXTURE_NIGHT);
    fold_rejected();
    fold_rejected();
    CHECK_EQ_U64(t, g_slice.n_rejected, 2);
    CHECK_EQ_U64(t, g_slice.n_nights, 2);
}

static void t_rejected_count_saturates(ctest_t *t) {
    reset();
    g_slice.n_rejected = UINT32_MAX;
    fold_rejected();
    CHECK_EQ_U64(t, g_slice.n_rejected, UINT32_MAX);
}

static void t_commands_and_wrong_versions_change_nothing(ctest_t *t) {
    forecast_t record = fixture_forecast(FIXTURE_NIGHT, 10000, FIXTURE_MADE_UTC);
    ev_t command = fixture_put(&record);
    ev_t old_version = fixture_event(FORECAST_SET, &record, sizeof record);
    ev_t drop = fixture_drop(FIXTURE_NIGHT);
    reset();
    old_version.h.ver = 2;
    forecast_fold(&g_slice, &command);
    forecast_fold(&g_slice, &old_version);
    forecast_fold(&g_slice, &drop);
    CHECK_EQ_MEM(t, &g_slice, sizeof g_slice, &g_empty, sizeof g_empty);
}

static void t_null_arguments_change_nothing(ctest_t *t) {
    forecast_t record = fixture_forecast(FIXTURE_NIGHT, 10000, FIXTURE_MADE_UTC);
    ev_t fact = fixture_event(FORECAST_SET, &record, sizeof record);
    reset();
    forecast_fold(NULL, &fact);
    forecast_fold(&g_slice, NULL);
    CHECK_EQ_MEM(t, &g_slice, sizeof g_slice, &g_empty, sizeof g_empty);
}

CTEST_SUITE("forecast_fold",
    {"set_inserts_into_an_empty_slice", t_set_inserts_into_an_empty_slice},
    {"sets_keep_nights_ascending", t_sets_keep_nights_ascending},
    {"set_replaces_the_record_of_its_night", t_set_replaces_the_record_of_its_night},
    {"same_set_twice_leaves_identical_bytes", t_same_set_twice_leaves_identical_bytes},
    {"cleared_removes_the_night_and_keeps_order", t_cleared_removes_the_night_and_keeps_order},
    {"cleared_of_an_unknown_night_changes_nothing", t_cleared_of_an_unknown_night_changes_nothing},
    {"clearing_every_night_gives_the_empty_slice", t_clearing_every_night_gives_the_empty_slice},
    {"rejected_counts_and_changes_no_night", t_rejected_counts_and_changes_no_night},
    {"rejected_count_saturates", t_rejected_count_saturates},
    {"commands_and_wrong_versions_change_nothing", t_commands_and_wrong_versions_change_nothing},
    {"null_arguments_change_nothing", t_null_arguments_change_nothing})
