#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/euro/euro.h"

static bool euro_of(int64_t cents, uint16_t currency, int64_t expected) {
    int64_t euro = 12345;
    return euro_from_cents(cents, currency, &euro) && euro == expected;
}

static void t_euro_amounts_convert_bgn_at_the_fixed_rate(ctest_t *test) {
    CHECK(test, euro_of(43738, EURO_CURRENCY_EUR, 43738));
    CHECK(test, euro_of(-500, EURO_CURRENCY_EUR, -500));
    CHECK(test, euro_of(85543, EURO_CURRENCY_BGN, 43737));
    CHECK(test, euro_of(-85543, EURO_CURRENCY_BGN, -43737));
    CHECK(test, euro_of(1, EURO_CURRENCY_BGN, 1));
    CHECK(test, euro_of(-1, EURO_CURRENCY_BGN, -1));
    CHECK(test, euro_of(196, EURO_CURRENCY_BGN, 100));
    CHECK(test, euro_of(195583, EURO_CURRENCY_BGN, 100000));
    CHECK(test, euro_of(0, EURO_CURRENCY_BGN, 0));
}

static void t_other_currencies_and_a_missing_slot_are_refused(ctest_t *test) {
    int64_t euro = 99;
    CHECK(test, !euro_from_cents(10000, 840, &euro));
    CHECK_EQ_I64(test, euro, 0);
    CHECK(test, !euro_from_cents(10000, 0, &euro));
    CHECK(test, !euro_from_cents(INT64_MAX, EURO_CURRENCY_BGN, &euro));
    CHECK(test, !euro_from_cents(100, EURO_CURRENCY_EUR, NULL));
}

static void t_the_fixed_rate_constants_are_the_official_ones(ctest_t *test) {
    CHECK_EQ_I64(test, EURO_CURRENCY_EUR, 978);
    CHECK_EQ_I64(test, EURO_CURRENCY_BGN, 975);
    CHECK_EQ_I64(test, EURO_BGN_PER_EUR_SCALED, 195583);
    CHECK_EQ_I64(test, EURO_BGN_RATE_SCALE, 100000);
}

static void t_halves_round_away_from_zero_in_both_signs(ctest_t *test) {
    CHECK(test, euro_of(98, EURO_CURRENCY_BGN, 50));
    CHECK(test, euro_of(-98, EURO_CURRENCY_BGN, -50));
    CHECK(test, euro_of(97, EURO_CURRENCY_BGN, 50));
    CHECK(test, euro_of(-97, EURO_CURRENCY_BGN, -50));
    CHECK(test, euro_of(2, EURO_CURRENCY_BGN, 1));
    CHECK(test, euro_of(-2, EURO_CURRENCY_BGN, -1));
}

static void t_bgn_amounts_just_either_side_of_a_half_round_to_the_nearest_cent(ctest_t *test) {
    CHECK(test, euro_of(75541, EURO_CURRENCY_BGN, 38623));
    CHECK(test, euro_of(-75541, EURO_CURRENCY_BGN, -38623));
    CHECK(test, euro_of(120042, EURO_CURRENCY_BGN, 61377));
    CHECK(test, euro_of(-120042, EURO_CURRENCY_BGN, -61377));
}

static void t_euro_amounts_pass_through_at_the_extremes(ctest_t *test) {
    CHECK(test, euro_of(INT64_MAX, EURO_CURRENCY_EUR, INT64_MAX));
    CHECK(test, euro_of(INT64_MIN, EURO_CURRENCY_EUR, INT64_MIN));
}

CTEST_SUITE("euro_convert",
    {"euro_amounts_convert_bgn_at_the_fixed_rate", t_euro_amounts_convert_bgn_at_the_fixed_rate},
    {"other_currencies_and_a_missing_slot_are_refused", t_other_currencies_and_a_missing_slot_are_refused},
    {"the_fixed_rate_constants_are_the_official_ones", t_the_fixed_rate_constants_are_the_official_ones},
    {"halves_round_away_from_zero_in_both_signs", t_halves_round_away_from_zero_in_both_signs},
    {"bgn_amounts_just_either_side_of_a_half_round_to_the_nearest_cent",
     t_bgn_amounts_just_either_side_of_a_half_round_to_the_nearest_cent},
    {"euro_amounts_pass_through_at_the_extremes", t_euro_amounts_pass_through_at_the_extremes})
