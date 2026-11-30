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

static void reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
    memset(g_out, 0, sizeof g_out);
}

static unsigned react_put(const forecast_t *put) {
    ev_t command = fixture_put(put);
    return fixture_react(&g_slice, &command, g_out, 4);
}

static void expect_refused(ctest_t *t, const forecast_t *put, uint8_t reason) {
    CHECK_EQ_U64(t, react_put(put), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_REJECTED);
    CHECK_EQ_U64(t, fixture_reason(&g_out[0]), reason);
}

static void expect_set(ctest_t *t, const forecast_t *put) {
    forecast_t emitted;
    memset(&emitted, 0, sizeof emitted);
    CHECK_EQ_U64(t, react_put(put), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_SET);
    CHECK(t, ev_get(&g_out[0], fixture_row(FORECAST_SET), &emitted, sizeof emitted));
    CHECK_EQ_MEM(t, &emitted, sizeof emitted, put, sizeof *put);
}

static void store(const forecast_t *record) {
    fixture_fold_set(&g_slice, record);
}

static void t_valid_put_emits_set_with_corr_and_time_of_the_command(ctest_t *t) {
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    ev_t command = fixture_put(&put);
    reset();
    command.h.corr = 77;
    command.h.mono_ms = 5150;
    command.h.seq = 9;
    CHECK_EQ_U64(t, fixture_react(&g_slice, &command, g_out, 4), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, FORECAST_SET);
    CHECK_EQ_U64(t, g_out[0].h.ver, FORECAST_TYPE_VERSION);
    CHECK_EQ_U64(t, g_out[0].h.corr, 77);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, 5150);
    CHECK_EQ_U64(t, g_out[0].h.seq, 0);
    expect_set(t, &put);
}

static void t_put_with_expected_only_emits_set(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    reset();
    expect_set(t, &put);
}

static void t_unknown_has_bit_is_a_bad_field(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    reset();
    put.has = 16;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.has = 0x80;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
}

static void t_source_other_than_import_or_hand_is_a_bad_field(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    reset();
    put.source = 0;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.source = 3;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.source = FORECAST_SOURCE_HAND;
    expect_set(t, &put);
}

static void t_reserved_byte_not_zero_is_a_bad_field(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    reset();
    put.reserved[0] = 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.reserved[0] = 0;
    put.reserved[1] = 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
}

static void t_made_utc_not_positive_is_a_bad_field(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, 0);
    reset();
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.made_utc = -1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.made_utc = 1;
    expect_set(t, &put);
}

static void t_night_outside_2000_to_2099_is_a_bad_night(ctest_t *t) {
    forecast_t put = fixture_forecast(FORECAST_NIGHT_MIN - 1, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    reset();
    expect_refused(t, &put, FORECAST_REJECT_BAD_NIGHT);
    put.night = FORECAST_NIGHT_MAX + 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_NIGHT);
    put.night = FORECAST_NIGHT_MIN;
    expect_set(t, &put);
    put.night = FORECAST_NIGHT_MAX;
    expect_set(t, &put);
}

static void t_amount_out_of_range_is_a_bad_amount(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, -1, FIXTURE_MADE_UTC);
    reset();
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.expected_cents = FORECAST_MAX_CENTS + 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    put.low_cents = -1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    put.high_cents = FORECAST_MAX_CENTS + 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
}

static void t_largest_and_zero_amounts_are_accepted(ctest_t *t) {
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FORECAST_MAX_CENTS, FIXTURE_MADE_UTC);
    reset();
    put.has = FORECAST_HAS_HIGH | FORECAST_HAS_LOW;
    put.high_cents = FORECAST_MAX_CENTS;
    expect_set(t, &put);
    put = fixture_forecast(FIXTURE_NIGHT, 0, FIXTURE_MADE_UTC);
    expect_set(t, &put);
}

static void expect_part_needs_its_bit(ctest_t *t, uint8_t bit) {
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    put.has = (uint8_t)(put.has & ~bit);
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
}

static void t_part_without_its_has_bit_is_a_bad_amount(ctest_t *t) {
    reset();
    expect_part_needs_its_bit(t, FORECAST_HAS_LOW);
    expect_part_needs_its_bit(t, FORECAST_HAS_HIGH);
    expect_part_needs_its_bit(t, FORECAST_HAS_BAR);
    expect_part_needs_its_bit(t, FORECAST_HAS_DOOR);
}

static void t_low_above_or_high_below_expected_is_a_bad_amount(ctest_t *t) {
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    reset();
    put.low_cents = put.expected_cents + 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.low_cents = put.expected_cents;
    put.high_cents = put.expected_cents - 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.high_cents = put.expected_cents;
    expect_set(t, &put);
}

static void t_bar_and_door_above_expected_is_a_bad_amount(ctest_t *t) {
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    reset();
    put.door_cents = put.expected_cents - put.bar_cents + 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.door_cents = put.expected_cents - put.bar_cents;
    expect_set(t, &put);
    put.has = FORECAST_HAS_BAR;
    put.low_cents = put.high_cents = put.door_cents = 0;
    put.bar_cents = put.expected_cents + 1;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
}

static void t_refusal_carries_night_command_and_reason(ctest_t *t) {
    forecast_t put = fixture_forecast(FORECAST_NIGHT_MAX + 5, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    ev_t command = fixture_put(&put);
    forecast_rejected_t refusal;
    reset();
    command.h.corr = 41;
    CHECK_EQ_U64(t, fixture_react(&g_slice, &command, g_out, 4), 1);
    refusal = fixture_refusal(&g_out[0]);
    CHECK_EQ_I64(t, refusal.night, FORECAST_NIGHT_MAX + 5);
    CHECK_EQ_U64(t, refusal.command, FORECAST_PUT);
    CHECK_EQ_U64(t, refusal.reason, FORECAST_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, refusal.reserved, 0);
    CHECK_EQ_U64(t, g_out[0].h.corr, 41);
}

static void t_first_failure_in_check_order_wins(ctest_t *t) {
    forecast_t put = fixture_forecast(FORECAST_NIGHT_MIN - 1, -1, 0);
    forecast_t stored = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC + 100);
    reset();
    expect_refused(t, &put, FORECAST_REJECT_BAD_FIELD);
    put.made_utc = FIXTURE_MADE_UTC;
    expect_refused(t, &put, FORECAST_REJECT_BAD_NIGHT);
    store(&stored);
    put.night = FIXTURE_NIGHT;
    expect_refused(t, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.expected_cents = FIXTURE_EXPECTED + 1;
    expect_refused(t, &put, FORECAST_REJECT_OLDER);
}

static void t_later_made_utc_replaces(ctest_t *t) {
    forecast_t stored = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 1);
    reset();
    store(&stored);
    expect_set(t, &put);
}

static void t_equal_made_utc_with_other_values_replaces(ctest_t *t) {
    forecast_t stored = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED + 500, FIXTURE_MADE_UTC);
    reset();
    store(&stored);
    expect_set(t, &put);
}

static void t_earlier_made_utc_is_refused_older(ctest_t *t) {
    forecast_t hand = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 3600);
    forecast_t import = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    reset();
    store(&hand);
    expect_refused(t, &import, FORECAST_REJECT_OLDER);
    CHECK_EQ_I64(t, fixture_refusal(&g_out[0]).night, FIXTURE_NIGHT);
}

static void t_identical_put_emits_nothing(ctest_t *t) {
    forecast_t stored = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    reset();
    store(&stored);
    CHECK_EQ_U64(t, react_put(&stored), 0);
}

static void t_same_figures_made_later_emit_nothing(ctest_t *t) {
    forecast_t stored = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 3600);
    reset();
    store(&stored);
    CHECK_EQ_U64(t, react_put(&put), 0);
}

static void expect_one_figure_changed_is_set(ctest_t *t, size_t offset) {
    forecast_t stored = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 3600);
    int64_t cents;
    memcpy(&cents, (unsigned char *)&put + offset, sizeof cents);
    cents += offset == offsetof(forecast_t, high_cents) ? 1 : -1;
    memcpy((unsigned char *)&put + offset, &cents, sizeof cents);
    store(&stored);
    expect_set(t, &put);
}

static void t_one_figure_different_made_later_is_set(ctest_t *t) {
    reset();
    expect_one_figure_changed_is_set(t, offsetof(forecast_t, low_cents));
    reset();
    expect_one_figure_changed_is_set(t, offsetof(forecast_t, high_cents));
    reset();
    expect_one_figure_changed_is_set(t, offsetof(forecast_t, bar_cents));
    reset();
    expect_one_figure_changed_is_set(t, offsetof(forecast_t, door_cents));
}

static void t_expected_or_parts_given_different_made_later_is_set(ctest_t *t) {
    forecast_t stored = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC);
    forecast_t put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED + 1, FIXTURE_MADE_UTC + 3600);
    reset();
    store(&stored);
    expect_set(t, &put);
    reset();
    store(&stored);
    put = fixture_forecast(FIXTURE_NIGHT, FIXTURE_EXPECTED, FIXTURE_MADE_UTC + 3600);
    put.has = FORECAST_HAS_LOW;
    expect_set(t, &put);
}

static void t_same_figures_from_another_source_is_set(ctest_t *t) {
    forecast_t stored = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 3600);
    reset();
    put.source = stored.source == FORECAST_SOURCE_HAND ? FORECAST_SOURCE_IMPORT : FORECAST_SOURCE_HAND;
    store(&stored);
    expect_set(t, &put);
}

static void t_same_figures_made_earlier_are_still_refused_older(ctest_t *t) {
    forecast_t stored = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC + 3600);
    forecast_t put = fixture_every_part(FIXTURE_NIGHT, FIXTURE_MADE_UTC);
    reset();
    store(&stored);
    expect_refused(t, &put, FORECAST_REJECT_OLDER);
}

CTEST_SUITE("forecast_put",
    {"valid_put_emits_set_with_corr_and_time_of_the_command", t_valid_put_emits_set_with_corr_and_time_of_the_command},
    {"put_with_expected_only_emits_set", t_put_with_expected_only_emits_set},
    {"unknown_has_bit_is_a_bad_field", t_unknown_has_bit_is_a_bad_field},
    {"source_other_than_import_or_hand_is_a_bad_field", t_source_other_than_import_or_hand_is_a_bad_field},
    {"reserved_byte_not_zero_is_a_bad_field", t_reserved_byte_not_zero_is_a_bad_field},
    {"made_utc_not_positive_is_a_bad_field", t_made_utc_not_positive_is_a_bad_field},
    {"night_outside_2000_to_2099_is_a_bad_night", t_night_outside_2000_to_2099_is_a_bad_night},
    {"amount_out_of_range_is_a_bad_amount", t_amount_out_of_range_is_a_bad_amount},
    {"largest_and_zero_amounts_are_accepted", t_largest_and_zero_amounts_are_accepted},
    {"part_without_its_has_bit_is_a_bad_amount", t_part_without_its_has_bit_is_a_bad_amount},
    {"low_above_or_high_below_expected_is_a_bad_amount", t_low_above_or_high_below_expected_is_a_bad_amount},
    {"bar_and_door_above_expected_is_a_bad_amount", t_bar_and_door_above_expected_is_a_bad_amount},
    {"refusal_carries_night_command_and_reason", t_refusal_carries_night_command_and_reason},
    {"first_failure_in_check_order_wins", t_first_failure_in_check_order_wins},
    {"later_made_utc_replaces", t_later_made_utc_replaces},
    {"equal_made_utc_with_other_values_replaces", t_equal_made_utc_with_other_values_replaces},
    {"earlier_made_utc_is_refused_older", t_earlier_made_utc_is_refused_older},
    {"identical_put_emits_nothing", t_identical_put_emits_nothing},
    {"same_figures_made_later_emit_nothing", t_same_figures_made_later_emit_nothing},
    {"one_figure_different_made_later_is_set", t_one_figure_different_made_later_is_set},
    {"expected_or_parts_given_different_made_later_is_set", t_expected_or_parts_given_different_made_later_is_set},
    {"same_figures_from_another_source_is_set", t_same_figures_from_another_source_is_set},
    {"same_figures_made_earlier_are_still_refused_older", t_same_figures_made_earlier_are_still_refused_older})
