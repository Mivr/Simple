#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argnum/tests/kit.h"

static const char net_text[] = "net: give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.";
static const char opening_text[] = "opening: give an amount with at most two decimals, at most 100000000 in size.";

static const args_field net_field = {.name = "net", .wrong = net_text, .low = -100000000, .high = 100000000};
static const args_field opening_field = {.name = "opening", .wrong = opening_text, .low = -10000000000,
                                         .high = 10000000000};
static const args_field signed_wide = {.name = "v", .wrong = "w", .low = INT64_MIN, .high = INT64_MAX};

static void t_amount_12_reads_signed_amounts_as_invoices_do(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"net\":437.38}", ARGS_GIVEN, "", 43738},       {"{\"net\":-437.38}", ARGS_GIVEN, "", -43738},
        {"{\"net\":-0}", ARGS_GIVEN, "", 0},               {"{\"net\":-0.5}", ARGS_GIVEN, "", -50},
        {"{\"net\":1000000}", ARGS_GIVEN, "", 100000000},  {"{\"net\":-1000000.00}", ARGS_GIVEN, "", -100000000},
        {"{\"net\":0.07}", ARGS_GIVEN, "", 7},             {"{}", ARGS_ABSENT, "", 0},
        {"{\"net\":1000000.01}", ARGS_FAILED, net_text, 0}, {"{\"net\":-1000000.01}", ARGS_FAILED, net_text, 0},
        {"{\"net\":\"437\"}", ARGS_FAILED, net_text, 0},   {"{\"net\":1e2}", ARGS_FAILED, net_text, 0},
        {"{\"net\":-1e2}", ARGS_FAILED, net_text, 0},      {"{\"net\":1.234}", ARGS_FAILED, net_text, 0},
        {"{\"net\":null}", ARGS_FAILED, net_text, 0},      {"{\"net\":[1]}", ARGS_FAILED, net_text, 0},
    };
    static const kit_amount_table table = {argnum_amount_12, &net_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_amount_rows(&table), "");
}

static void t_cents_9_reads_signed_balances_as_books_and_monthend_do(ctest_t *test) {
    static const char *const refused[] = {"100000000.01", "-100000000.01", "1000000000", "\"5\"", "5e0", "0.001",
                                          "-1E1",         "true",          "{}"};
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &opening_field, "100000000", 10000000000), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &opening_field, "-100000000.00", -10000000000), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &opening_field, "-0.00", 0), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &opening_field, "12.3", 1230), "");
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_STR(test, kit_amount_refuses(argnum_cents_9, &opening_field, refused[index]), "");
    }
}

static void t_amount_12_and_cents_9_differ_on_ten_unit_digits(ctest_t *test) {
    CHECK_EQ_STR(test, kit_amount_reads(argnum_amount_12, &signed_wide, "1234567890", 123456789000), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_cents_9, &signed_wide, "1234567890"), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_amount_12, &signed_wide, "-999999999999.99", -99999999999999), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &signed_wide, "-999999999.99", -99999999999), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_amount_12, &signed_wide, "-1000000000000"), "");
}

static void t_signed_and_unsigned_readers_differ_on_a_minus(ctest_t *test) {
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &signed_wide, "-1", -100), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_amount_12, &signed_wide, "-1", -100), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_9, &signed_wide, "-1"), "");
    CHECK_EQ_STR(test, kit_amount_refuses(argnum_euro_7, &signed_wide, "-0"), "");
    CHECK_EQ_STR(test, kit_amount_reads(argnum_cents_9, &signed_wide, "-0", 0), "");
}

static void t_a_signed_amount_outside_the_field_range_is_bad(ctest_t *test) {
    static const args_field split = {.name = "v", .wrong = "wrong type", .bad = "bad value", .low = -500, .high = 500};
    static const kit_row rows[] = {
        {"{\"v\":-5}", ARGS_GIVEN, "", -500},      {"{\"v\":5}", ARGS_GIVEN, "", 500},
        {"{\"v\":-5.01}", ARGS_FAILED, "bad value", 0}, {"{\"v\":5.01}", ARGS_FAILED, "bad value", 0},
        {"{\"v\":\"5\"}", ARGS_FAILED, "wrong type", 0}, {"{\"v\":false}", ARGS_FAILED, "wrong type", 0},
    };
    static const kit_amount_table books = {argnum_cents_9, &split, rows, sizeof rows / sizeof rows[0]};
    static const kit_amount_table invoices = {argnum_amount_12, &split, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_amount_rows(&books), "");
    CHECK_EQ_STR(test, kit_amount_rows(&invoices), "");
}

CTEST_SUITE("argnum_signed",
            {"amount_12_reads_signed_amounts_as_invoices_do", t_amount_12_reads_signed_amounts_as_invoices_do},
            {"cents_9_reads_signed_balances_as_books_and_monthend_do",
             t_cents_9_reads_signed_balances_as_books_and_monthend_do},
            {"amount_12_and_cents_9_differ_on_ten_unit_digits", t_amount_12_and_cents_9_differ_on_ten_unit_digits},
            {"signed_and_unsigned_readers_differ_on_a_minus", t_signed_and_unsigned_readers_differ_on_a_minus},
            {"a_signed_amount_outside_the_field_range_is_bad", t_a_signed_amount_outside_the_field_range_is_bad})
