#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argnum/tests/kit.h"

enum { READERS = 5, SPELLING_BYTES = 512, LONG_DIGITS = 400 };

typedef struct reader_digits {
    kit_amount_reader read;
    size_t unit_digits;
} reader_digits;

static const reader_digits readers[READERS] = {
    {argnum_euro_7, ARGNUM_EURO_7_DIGITS},     {argnum_euro_9, ARGNUM_EURO_9_DIGITS},
    {argnum_amount_12, ARGNUM_AMOUNT_12_DIGITS}, {argnum_cents_9, ARGNUM_CENTS_9_DIGITS},
    {argnum_pos_price, ARGNUM_POS_PRICE_DIGITS},
};

static const args_field wide_field = {.name = "v", .wrong = "w", .low = INT64_MIN, .high = INT64_MAX};

static char spelling[SPELLING_BYTES];

static void repeated(char digit, size_t count) {
    memset(spelling, digit, count);
    spelling[count] = '\0';
}

static int64_t nines(size_t count) {
    int64_t number = 0;
    for (size_t index = 0; index < count; index++) number = number * 10 + 9;
    return number;
}

static size_t digit_count_wrongly_read(const reader_digits *reader, size_t count, const char *fraction,
                                       int64_t fraction_cents) {
    int64_t units = nines(count);
    repeated('9', count);
    strcat(spelling, fraction);
    if (count > reader->unit_digits) return kit_amount_refuses(reader->read, &wide_field, spelling)[0] != '\0';
    return kit_amount_reads(reader->read, &wide_field, spelling, units * 100 + fraction_cents)[0] != '\0';
}

static void t_every_unit_digit_count_up_to_one_past_the_limit(ctest_t *test) {
    size_t wrong = 0;
    for (size_t reader = 0; reader < READERS; reader++) {
        for (size_t count = 1; count <= readers[reader].unit_digits + 1; count++) {
            wrong += digit_count_wrongly_read(&readers[reader], count, "", 0);
            wrong += digit_count_wrongly_read(&readers[reader], count, ".9", 90);
            wrong += digit_count_wrongly_read(&readers[reader], count, ".99", 99);
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_every_decimal_count_up_to_one_past_the_limit(ctest_t *test) {
    static const char *const fractions[] = {"1", "1.0", "1.00", "1.000", "1.5", "1.05", "1.50", "1.055", "0.1", "0.01"};
    static const int64_t cents[] = {100, 100, 100, -1, 150, 105, 150, -1, 10, 1};
    size_t wrong = 0;
    for (size_t reader = 0; reader < READERS; reader++) {
        for (size_t index = 0; index < sizeof cents / sizeof cents[0]; index++) {
            const char *got = cents[index] < 0 ? kit_amount_refuses(readers[reader].read, &wide_field, fractions[index])
                                               : kit_amount_reads(readers[reader].read, &wide_field, fractions[index],
                                                                  cents[index]);
            wrong += got[0] != '\0';
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_the_largest_amounts_do_not_overflow(ctest_t *test) {
    CHECK_EQ_STR(test, kit_amount_reads(argnum_amount_12, &wide_field, "999999999999.99", 99999999999999), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_amount_12, &wide_field, "-999999999999.99", -99999999999999), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_amount_12, &wide_field, "9999999999999.99"), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_amount_12, &wide_field, "-9999999999999"), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &wide_field, "-999999999.99", -99999999999), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_9, &wide_field, "999999999.99", 99999999999), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_euro_7, &wide_field, "9999999.99", 999999999), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_pos_price, &wide_field, "\"9999.99\"", 999999), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_pos_price, &wide_field, "\"0000.00\"", 0), "");
}

static void t_a_very_long_number_is_refused(ctest_t *test) {
    size_t wrong = 0;
    repeated('9', LONG_DIGITS);
    for (size_t reader = 0; reader < READERS; reader++) {
        wrong += kit_amount_refuses(readers[reader].read, &wide_field, spelling)[0] != '\0';
    }
    memcpy(spelling, "1.", 2);
    for (size_t reader = 0; reader < READERS; reader++) {
        wrong += kit_amount_refuses(readers[reader].read, &wide_field, spelling)[0] != '\0';
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_the_range_ends_are_inclusive(ctest_t *test) {
    static const args_field narrow = {.name = "v", .wrong = "w", .bad = "b", .low = 5, .high = 7};
    for (size_t reader = 0; reader < READERS; reader++) {
        CHECK_EQ_STR(test, kit_amount_reads(readers[reader].read, &narrow, "0.05", 5), "");
        CHECK_EQ_STR(test, kit_amount_reads(readers[reader].read, &narrow, "0.07", 7), "");
        CHECK_EQ_STR(test, kit_amount_refuses(readers[reader].read, &narrow, "0.04"), "");
        CHECK_EQ_STR(test, kit_amount_refuses(readers[reader].read, &narrow, "0.08"), "");
    }
}

CTEST_SUITE("argnum_limits",
            {"every_unit_digit_count_up_to_one_past_the_limit", t_every_unit_digit_count_up_to_one_past_the_limit},
            {"every_decimal_count_up_to_one_past_the_limit", t_every_decimal_count_up_to_one_past_the_limit},
            {"the_largest_amounts_do_not_overflow", t_the_largest_amounts_do_not_overflow},
            {"a_very_long_number_is_refused", t_a_very_long_number_is_refused},
            {"the_range_ends_are_inclusive", t_the_range_ends_are_inclusive})
