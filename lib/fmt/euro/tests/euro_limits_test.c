#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/euro/euro.h"

static bool converts(int64_t cents) {
    int64_t euro = 7;
    return euro_from_cents(cents, EURO_CURRENCY_BGN, &euro);
}

static void t_the_input_maximum_is_the_largest_bgn_amount_that_converts(ctest_t *test) {
    int64_t limit = euro_input_max();
    CHECK(test, converts(limit));
    CHECK(test, converts(-limit));
    CHECK(test, !converts(limit + 1));
    CHECK(test, !converts(-limit - 1));
    CHECK(test, !converts(INT64_MAX));
    CHECK(test, !converts(INT64_MIN));
}

static void t_a_refused_amount_leaves_zero_in_the_answer(ctest_t *test) {
    int64_t euro = 5;
    CHECK(test, !euro_from_cents(INT64_MIN, EURO_CURRENCY_BGN, &euro));
    CHECK_EQ_I64(test, euro, 0);
    euro = 5;
    CHECK(test, !euro_from_cents(euro_input_max() + 1, EURO_CURRENCY_BGN, &euro));
    CHECK_EQ_I64(test, euro, 0);
}

static void t_the_largest_amount_converts_without_overflow(ctest_t *test) {
    int64_t euro = 0;
    CHECK(test, euro_from_cents(euro_input_max(), EURO_CURRENCY_BGN, &euro));
    CHECK(test, euro > 0);
    CHECK(test, euro < euro_input_max());
    CHECK(test, euro_from_cents(-euro_input_max(), EURO_CURRENCY_BGN, &euro));
    CHECK(test, euro < 0);
}

static void t_every_other_currency_code_is_refused(ctest_t *test) {
    uint32_t currency;
    int64_t euro = 1;
    int64_t accepted = 0;
    for (currency = 0; currency <= UINT16_MAX; currency++) {
        accepted += euro_from_cents(100, (uint16_t)currency, &euro) ? 1 : 0;
    }
    CHECK_EQ_I64(test, accepted, 2);
}

CTEST_SUITE("euro_limits",
    {"the_input_maximum_is_the_largest_bgn_amount_that_converts", t_the_input_maximum_is_the_largest_bgn_amount_that_converts},
    {"a_refused_amount_leaves_zero_in_the_answer", t_a_refused_amount_leaves_zero_in_the_answer},
    {"the_largest_amount_converts_without_overflow", t_the_largest_amount_converts_without_overflow},
    {"every_other_currency_code_is_refused", t_every_other_currency_code_is_refused})
