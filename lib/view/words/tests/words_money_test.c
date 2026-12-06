#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/euro/euro.h"
#include "lib/view/words/tests/kit.h"

enum { CURRENCY_USD = 840, CURRENCY_UNKNOWN = 999 };

static const char *euro_of(int64_t cents) {
    words_put_euro(kit_begin(), KIT_KEY, cents);
    return kit_end();
}

static const char *signed_of(int64_t cents) {
    words_put_signed(kit_begin(), KIT_KEY, cents);
    return kit_end();
}

static const char *money_of(int64_t cents, uint16_t currency) {
    words_put_money(kit_begin(), KIT_KEY, cents, currency);
    return kit_end();
}

static const char *blank_of(int64_t cents, uint16_t currency) {
    words_put_money_blank_code(kit_begin(), KIT_KEY, cents, currency);
    return kit_end();
}

static const char *cents_of(int64_t cents) {
    static char shown[WORDS_CENTS_BYTES + 1];
    size_t length = words_cents_text(cents, shown, WORDS_CENTS_BYTES);
    shown[length] = '\0';
    return shown;
}

static void t_cents_are_units_a_point_and_two_digits(ctest_t *test) {
    CHECK_EQ_STR(test, cents_of(0), "0.00");
    CHECK_EQ_STR(test, cents_of(5), "0.05");
    CHECK_EQ_STR(test, cents_of(-5), "-0.05");
    CHECK_EQ_STR(test, cents_of(12345), "123.45");
    CHECK_EQ_STR(test, cents_of(INT64_MAX), "92233720368547758.07");
    CHECK_EQ_STR(test, cents_of(INT64_MIN), "-92233720368547758.08");
}

static void t_the_cents_text_needs_its_bytes(ctest_t *test) {
    char shown[WORDS_CENTS_BYTES];
    CHECK_EQ_U64(test, words_cents_text(1, shown, WORDS_CENTS_BYTES - 1), 0);
    CHECK_EQ_U64(test, words_cents_text(1, NULL, sizeof shown), 0);
    CHECK_EQ_U64(test, words_cents_text(1, shown, sizeof shown), 4);
}

static void t_a_euro_amount_ends_in_eur(ctest_t *test) {
    CHECK_EQ_STR(test, euro_of(0), "0.00 EUR");
    CHECK_EQ_STR(test, euro_of(-1), "-0.01 EUR");
    CHECK_EQ_STR(test, euro_of(250000), "2500.00 EUR");
    CHECK_EQ_STR(test, euro_of(INT64_MIN), "-92233720368547758.08 EUR");
}

static void t_a_signed_amount_shows_plus_from_zero_up(ctest_t *test) {
    CHECK_EQ_STR(test, signed_of(0), "+0.00");
    CHECK_EQ_STR(test, signed_of(1), "+0.01");
    CHECK_EQ_STR(test, signed_of(-1), "-0.01");
    CHECK_EQ_STR(test, signed_of(INT64_MAX), "+92233720368547758.07");
    CHECK_EQ_STR(test, signed_of(INT64_MIN), "-92233720368547758.08");
}

static void t_a_known_currency_is_its_code(ctest_t *test) {
    words_put_code(kit_begin(), KIT_KEY, EURO_CURRENCY_EUR);
    CHECK_EQ_STR(test, kit_end(), "EUR");
    words_put_code(kit_begin(), KIT_KEY, 949);
    CHECK_EQ_STR(test, kit_end(), "TRY");
    CHECK_EQ_STR(test, words_currency_code(CURRENCY_USD).ptr, "USD");
    CHECK_EQ_U64(test, words_currency_code(CURRENCY_USD).len, 3);
}

static void t_an_unknown_currency_is_its_number(ctest_t *test) {
    words_put_code(kit_begin(), KIT_KEY, 0);
    CHECK_EQ_STR(test, kit_end(), "currency 0");
    words_put_code(kit_begin(), KIT_KEY, UINT16_MAX);
    CHECK_EQ_STR(test, kit_end(), "currency 65535");
    CHECK(test, words_currency_code(CURRENCY_UNKNOWN).ptr == NULL);
    CHECK_EQ_U64(test, words_currency_code(CURRENCY_UNKNOWN).len, 0);
}

static void t_a_sum_is_the_amount_and_its_code(ctest_t *test) {
    words_put_sum(kit_begin(), KIT_KEY, 1200, EURO_CURRENCY_BGN);
    CHECK_EQ_STR(test, kit_end(), "12.00 BGN");
    words_put_sum(kit_begin(), KIT_KEY, -1, CURRENCY_UNKNOWN);
    CHECK_EQ_STR(test, kit_end(), "-0.01 currency 999");
}

static void t_money_shows_its_euro_value_when_not_in_euro(ctest_t *test) {
    CHECK_EQ_STR(test, money_of(1200, EURO_CURRENCY_EUR), "12.00 EUR");
    CHECK_EQ_STR(test, money_of(195583, EURO_CURRENCY_BGN), "1955.83 BGN (1000.00 EUR)");
    CHECK_EQ_STR(test, money_of(-195583, EURO_CURRENCY_BGN), "-1955.83 BGN (-1000.00 EUR)");
    CHECK_EQ_STR(test, money_of(0, EURO_CURRENCY_BGN), "0.00 BGN (0.00 EUR)");
}

static void t_money_without_a_euro_value_says_so(ctest_t *test) {
    CHECK_EQ_STR(test, money_of(100, CURRENCY_USD), "1.00 USD (no euro value)");
    CHECK_EQ_STR(test, money_of(100, CURRENCY_UNKNOWN), "1.00 currency 999 (no euro value)");
    CHECK_EQ_STR(test, money_of(INT64_MAX, EURO_CURRENCY_BGN), "92233720368547758.07 BGN (no euro value)");
}

static void t_money_with_a_blank_code_leaves_an_unknown_code_out(ctest_t *test) {
    CHECK_EQ_STR(test, blank_of(100, CURRENCY_UNKNOWN), "1.00  (no euro value)");
    CHECK_EQ_STR(test, blank_of(100, CURRENCY_USD), "1.00 USD (no euro value)");
    CHECK_EQ_STR(test, blank_of(195583, EURO_CURRENCY_BGN), "1955.83 BGN (1000.00 EUR)");
    CHECK_EQ_STR(test, blank_of(-7, EURO_CURRENCY_EUR), "-0.07 EUR");
}

static void t_a_count_takes_the_noun_for_one_or_many(ctest_t *test) {
    const words_noun noun = {.one = "night", .many = "nights"};
    words_put_count(kit_begin(), KIT_KEY, 0, &noun);
    CHECK_EQ_STR(test, kit_end(), "0 nights");
    words_put_count(kit_begin(), KIT_KEY, 1, &noun);
    CHECK_EQ_STR(test, kit_end(), "1 night");
    words_put_count(kit_begin(), KIT_KEY, 2, &noun);
    CHECK_EQ_STR(test, kit_end(), "2 nights");
    words_put_count(kit_begin(), KIT_KEY, UINT64_MAX, &noun);
    CHECK_EQ_STR(test, kit_end(), "18446744073709551615 nights");
}

static void t_a_count_without_a_noun_is_the_number_and_a_space(ctest_t *test) {
    const words_noun empty = {.one = NULL, .many = NULL};
    words_put_count(kit_begin(), KIT_KEY, 1, NULL);
    CHECK_EQ_STR(test, kit_end(), "1 ");
    words_put_count(kit_begin(), KIT_KEY, 3, &empty);
    CHECK_EQ_STR(test, kit_end(), "3 ");
}

static void t_the_number_cells_carry_the_key_given(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 1, 0, ROWS_TAG_CENTS, KIT_KEY, 5, 0, 0, 0, 0, 0, 0, 0,
                                             ROWS_TAG_LITERAL, 4, 0, ' ', 'E', 'U', 'R'};
    CHECK_EQ_STR(test, euro_of(5), "0.05 EUR");
    CHECK_EQ_MEM(test, kit_cells(), kit_cells_bytes(), expected, sizeof expected);
}

CTEST_SUITE("words_money",
    {"cents_are_units_a_point_and_two_digits", t_cents_are_units_a_point_and_two_digits},
    {"the_cents_text_needs_its_bytes", t_the_cents_text_needs_its_bytes},
    {"a_euro_amount_ends_in_eur", t_a_euro_amount_ends_in_eur},
    {"a_signed_amount_shows_plus_from_zero_up", t_a_signed_amount_shows_plus_from_zero_up},
    {"a_known_currency_is_its_code", t_a_known_currency_is_its_code},
    {"an_unknown_currency_is_its_number", t_an_unknown_currency_is_its_number},
    {"a_sum_is_the_amount_and_its_code", t_a_sum_is_the_amount_and_its_code},
    {"money_shows_its_euro_value_when_not_in_euro", t_money_shows_its_euro_value_when_not_in_euro},
    {"money_without_a_euro_value_says_so", t_money_without_a_euro_value_says_so},
    {"money_with_a_blank_code_leaves_an_unknown_code_out", t_money_with_a_blank_code_leaves_an_unknown_code_out},
    {"a_count_takes_the_noun_for_one_or_many", t_a_count_takes_the_noun_for_one_or_many},
    {"a_count_without_a_noun_is_the_number_and_a_space", t_a_count_without_a_noun_is_the_number_and_a_space},
    {"the_number_cells_carry_the_key_given", t_the_number_cells_carry_the_key_given})
