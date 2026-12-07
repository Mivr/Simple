#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/forecast/tests/forecast_bench.h"

enum { MICROS = 1000000 };

static void expect_replaced(ctest_t *test, const forecast_record *put, const forecast_record *stored) {
    forecast_record hand = *put;
    bench_answer answer = {.outcome = MONEY_OUTCOME_CHANGED, .night = put->night, .replaced = stored};
    hand.source = MONEY_FORECAST_HAND;
    CHECK_EQ_I64(test, bench_put_at(put, false), EVTEST_OK);
    CHECK_EQ_U64(test, forecast_bench_count(), 2);
    CHECK(test, bench_is_set(0, &hand));
    CHECK(test, forecast_bench_is_answered(1, &answer));
}

static void expect_set(ctest_t *test, const forecast_record *put) {
    expect_replaced(test, put, NULL);
}

static void expect_refused(ctest_t *test, const forecast_record *put, uint8_t reason) {
    CHECK_EQ_I64(test, bench_put_at(put, false), EVTEST_OK);
    CHECK(test, forecast_bench_refused_with(put->night, reason));
}

static void expect_nothing_set(ctest_t *test, const forecast_record *put) {
    bench_answer answer = {.outcome = MONEY_OUTCOME_UNCHANGED, .night = put->night};
    CHECK_EQ_I64(test, bench_put_at(put, false), EVTEST_OK);
    CHECK(test, bench_only_answer(&answer));
}

static void t_valid_put_emits_set_with_corr_and_time_of_the_command(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    uint64_t cause;
    CHECK(test, forecast_bench_open());
    cause = evtest_next_seq(&forecast_bench_kit()->bench);
    expect_set(test, &put);
    CHECK(test, evtest_outputs_caused_by(&forecast_bench_kit()->bench, cause, (int64_t)BENCH_MADE * MICROS));
}

static void t_put_with_expected_only_emits_set(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    expect_set(test, &put);
}

static void t_unknown_has_bit_is_a_bad_field(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    put.has = 16;
    expect_refused(test, &put, MONEY_FORECAST_REJECT_BAD_FIELD);
    put.has = 0x80;
    expect_refused(test, &put, MONEY_FORECAST_REJECT_BAD_FIELD);
}

static void t_a_put_is_always_a_hand_edit(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    put.source = MONEY_FORECAST_IMPORT;
    expect_set(test, &put);
    CHECK_EQ_U64(test, bench_nights()->record[0].source, 0);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(forecast_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_nights()->record[0].source, MONEY_FORECAST_HAND);
}

static void t_made_utc_not_positive_is_a_bad_field(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED, 0);
    CHECK(test, forecast_bench_open());
    expect_refused(test, &put, MONEY_FORECAST_REJECT_BAD_FIELD);
    put.made_utc = -1;
    expect_refused(test, &put, MONEY_FORECAST_REJECT_BAD_FIELD);
    put.made_utc = 1;
    expect_set(test, &put);
}

static void t_night_outside_2000_to_2099_is_a_bad_night(ctest_t *test) {
    forecast_record put = bench_record(MONEY_NIGHT_MIN - 1, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    expect_refused(test, &put, FORECAST_REJECT_BAD_NIGHT);
    put.night = MONEY_NIGHT_MAX + 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_NIGHT);
    put.night = MONEY_NIGHT_MIN;
    expect_set(test, &put);
    put.night = MONEY_NIGHT_MAX;
    expect_set(test, &put);
}

static void t_amount_out_of_range_is_a_bad_amount(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, -1, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.expected_cents = MONEY_FORECAST_MAX_CENTS + 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    put.low_cents = -1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    put.high_cents = MONEY_FORECAST_MAX_CENTS + 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
}

static void t_largest_and_zero_amounts_are_accepted(ctest_t *test) {
    forecast_record put = bench_record(BENCH_NIGHT, MONEY_FORECAST_MAX_CENTS, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    put.has = FORECAST_PART_HIGH | FORECAST_PART_LOW;
    put.high_cents = MONEY_FORECAST_MAX_CENTS;
    expect_set(test, &put);
    put = bench_record(BENCH_NIGHT, 0, BENCH_MADE);
    expect_set(test, &put);
}

static void expect_part_needs_its_bit(ctest_t *test, uint8_t bit) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    put.has = (uint8_t)(put.has & ~bit);
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
}

static void t_part_without_its_has_bit_is_a_bad_amount(ctest_t *test) {
    CHECK(test, forecast_bench_open());
    expect_part_needs_its_bit(test, FORECAST_PART_LOW);
    expect_part_needs_its_bit(test, FORECAST_PART_HIGH);
    expect_part_needs_its_bit(test, FORECAST_PART_BAR);
    expect_part_needs_its_bit(test, FORECAST_PART_DOOR);
}

static void t_low_above_or_high_below_expected_is_a_bad_amount(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    put.low_cents = put.expected_cents + 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.low_cents = put.expected_cents;
    put.high_cents = put.expected_cents - 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.high_cents = put.expected_cents;
    expect_set(test, &put);
}

static void t_bar_and_door_above_expected_is_a_bad_amount(ctest_t *test) {
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    put.door_cents = put.expected_cents - put.bar_cents + 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.door_cents = put.expected_cents - put.bar_cents;
    expect_set(test, &put);
    put.has = FORECAST_PART_BAR;
    put.low_cents = put.high_cents = put.door_cents = 0;
    put.bar_cents = put.expected_cents + 1;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
}

static void t_refusal_carries_night_command_and_reason(ctest_t *test) {
    forecast_record put = bench_record(MONEY_NIGHT_MAX + 5, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    expect_refused(test, &put, FORECAST_REJECT_BAD_NIGHT);
    CHECK(test, forecast_bench_is_rejected(0, MONEY_NIGHT_MAX + 5, FORECAST_REJECT_BAD_NIGHT));
    CHECK_EQ_U64(test, bench_reason_of(0), FORECAST_REJECT_BAD_NIGHT);
}

static void t_first_failure_in_check_order_wins(ctest_t *test) {
    forecast_record put = bench_record(MONEY_NIGHT_MIN - 1, -1, 0);
    forecast_record stored = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE + 100);
    CHECK(test, forecast_bench_open());
    expect_refused(test, &put, MONEY_FORECAST_REJECT_BAD_FIELD);
    put.made_utc = BENCH_MADE;
    expect_refused(test, &put, FORECAST_REJECT_BAD_NIGHT);
    CHECK(test, bench_store(&stored));
    put.night = BENCH_NIGHT;
    expect_refused(test, &put, FORECAST_REJECT_BAD_AMOUNT);
    put.expected_cents = BENCH_EXPECTED + 1;
    expect_refused(test, &put, MONEY_FORECAST_REJECT_OLDER);
}

static void t_later_made_utc_replaces(ctest_t *test) {
    forecast_record stored = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE + 1);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    expect_replaced(test, &put, &stored);
}

static void t_equal_made_utc_with_other_values_replaces(ctest_t *test) {
    forecast_record stored = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED + 500, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    expect_replaced(test, &put, &stored);
}

static void t_earlier_made_utc_is_refused_older(ctest_t *test) {
    forecast_record hand = bench_every_part(BENCH_NIGHT, BENCH_MADE + 3600);
    forecast_record import = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&hand));
    expect_refused(test, &import, MONEY_FORECAST_REJECT_OLDER);
    CHECK(test, forecast_bench_is_rejected(0, BENCH_NIGHT, MONEY_FORECAST_REJECT_OLDER));
}

static void t_identical_put_emits_nothing(ctest_t *test) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    expect_nothing_set(test, &stored);
}

static void t_same_figures_made_later_emit_nothing(ctest_t *test) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE + 3600);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    expect_nothing_set(test, &put);
    CHECK_EQ_I64(test, bench_nights()->record[0].made_utc, BENCH_MADE);
}

static void expect_one_figure_changed_is_set(ctest_t *test, size_t offset) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE + 3600);
    int64_t cents;
    memcpy(&cents, (unsigned char *)&put + offset, sizeof cents);
    cents += offset == offsetof(forecast_record, high_cents) ? 1 : -1;
    memcpy((unsigned char *)&put + offset, &cents, sizeof cents);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    expect_replaced(test, &put, &stored);
}

static void t_one_figure_different_made_later_is_set(ctest_t *test) {
    expect_one_figure_changed_is_set(test, offsetof(forecast_record, low_cents));
    expect_one_figure_changed_is_set(test, offsetof(forecast_record, high_cents));
    expect_one_figure_changed_is_set(test, offsetof(forecast_record, bar_cents));
    expect_one_figure_changed_is_set(test, offsetof(forecast_record, door_cents));
}

static void t_expected_or_parts_given_different_made_later_is_set(ctest_t *test) {
    forecast_record stored = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE);
    forecast_record put = bench_record(BENCH_NIGHT, BENCH_EXPECTED + 1, BENCH_MADE + 3600);
    CHECK(test, forecast_bench_open());
    stored.source = MONEY_FORECAST_HAND;
    CHECK(test, bench_store(&stored));
    expect_replaced(test, &put, &stored);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    put = bench_record(BENCH_NIGHT, BENCH_EXPECTED, BENCH_MADE + 3600);
    put.has = FORECAST_PART_LOW;
    expect_replaced(test, &put, &stored);
}

static void t_same_figures_from_another_source_is_set(ctest_t *test) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE + 3600);
    CHECK(test, forecast_bench_open());
    stored.source = MONEY_FORECAST_IMPORT;
    CHECK(test, bench_store(&stored));
    expect_replaced(test, &put, &stored);
}

static void t_same_figures_made_earlier_are_still_refused_older(ctest_t *test) {
    forecast_record stored = bench_every_part(BENCH_NIGHT, BENCH_MADE + 3600);
    forecast_record put = bench_every_part(BENCH_NIGHT, BENCH_MADE);
    CHECK(test, forecast_bench_open());
    CHECK(test, bench_store(&stored));
    expect_refused(test, &put, MONEY_FORECAST_REJECT_OLDER);
}

CTEST_SUITE("forecast_put",
            {"valid_put_emits_set_with_corr_and_time_of_the_command",
             t_valid_put_emits_set_with_corr_and_time_of_the_command},
            {"put_with_expected_only_emits_set", t_put_with_expected_only_emits_set},
            {"unknown_has_bit_is_a_bad_field", t_unknown_has_bit_is_a_bad_field},
            {"a_put_is_always_a_hand_edit", t_a_put_is_always_a_hand_edit},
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
            {"expected_or_parts_given_different_made_later_is_set",
             t_expected_or_parts_given_different_made_later_is_set},
            {"same_figures_from_another_source_is_set", t_same_figures_from_another_source_is_set},
            {"same_figures_made_earlier_are_still_refused_older", t_same_figures_made_earlier_are_still_refused_older})
