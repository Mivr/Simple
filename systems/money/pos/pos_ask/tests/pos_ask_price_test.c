#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

enum { PRODUCT_22_KEY = 3, ARGS_BYTES = 96 };

static const char eur_rule[] = "price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50";
static const char cents_rule[] = "price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR";

static char args[ARGS_BYTES];

static const char *reprice(const char *field, const char *value) {
    (void)snprintf(args, sizeof args, "{\"product_id\":22,\"%s\":%s}", field, value);
    return args;
}

static void open_menu(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
}

static void expect_price(ctest_t *test, const char *field, const char *value, int32_t cents) {
    pos_request_change change = {.key = PRODUCT_22_KEY, .mask = POS_FIELD_PRICE, .price_cents = cents};
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT, reprice(field, value), POS_REQUEST_CHANGE, &change,
                                     sizeof change));
}

static void expect_refused(ctest_t *test, const char *field, const char *value, const char *message) {
    CHECK(test, ask_bench_refused(POS_TOOL_UPDATE_PRODUCT, reprice(field, value), message));
}

static void t_euro_as_a_number_is_read_from_its_source_text(ctest_t *test) {
    open_menu(test);
    expect_price(test, "price_eur", "6.5", 650);
    expect_price(test, "price_eur", "6", 600);
    expect_price(test, "price_eur", "0.05", 5);
    expect_price(test, "price_eur", "1000", 100000);
    expect_price(test, "price_eur", "1000.00", 100000);
    expect_price(test, "price_eur", "0", 0);
}

static void t_euro_as_a_string_is_read_the_same_way(ctest_t *test) {
    open_menu(test);
    expect_price(test, "price_eur", "\"6.50\"", 650);
    expect_price(test, "price_eur", "\"6.5\"", 650);
    expect_price(test, "price_eur", "\"12\"", 1200);
    expect_price(test, "price_eur", "\"0006.50\"", 650);
}

static void t_euro_out_of_range_or_badly_written_is_refused(ctest_t *test) {
    static const char *const refused[] = {"1000.01", "\"1000.01\"", "\"6,50\"", "6.505", "1e2",  "-1",
                                          "\"-1\"",  "\"\"",        "\" 6.50\"", "\"6.\"", "\".5\"", "12345",
                                          "6.5e0",   "true",        "null",      "[6]",   "\"6.50 EUR\"", "1001"};
    open_menu(test);
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        expect_refused(test, "price_eur", refused[index], eur_rule);
    }
}

static void t_cents_are_a_json_integer_up_to_the_limit(ctest_t *test) {
    open_menu(test);
    expect_price(test, "price_cents", "650", 650);
    expect_price(test, "price_cents", "0", 0);
    expect_price(test, "price_cents", "100000", 100000);
}

static void t_cents_in_any_other_form_are_refused(ctest_t *test) {
    static const char *const refused[] = {"100001", "6.5", "\"650\"", "-1", "1e2", "650.0", "-0", "1000000", "null"};
    open_menu(test);
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        expect_refused(test, "price_cents", refused[index], cents_rule);
    }
}

static void t_the_new_price_is_shown_with_two_decimals(ctest_t *test) {
    pos_request_change change = {.key = 1, .mask = POS_FIELD_PRICE, .price_cents = 50};
    open_menu(test);
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"price_eur\":0.5}",
                                     POS_REQUEST_CHANGE, &change, sizeof change));
    change.price_cents = 1205;
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"price_cents\":1205}",
                                     POS_REQUEST_CHANGE, &change, sizeof change));
}

CTEST_SUITE("pos_ask_price",
            {"euro_as_a_number_is_read_from_its_source_text", t_euro_as_a_number_is_read_from_its_source_text},
            {"euro_as_a_string_is_read_the_same_way", t_euro_as_a_string_is_read_the_same_way},
            {"euro_out_of_range_or_badly_written_is_refused", t_euro_out_of_range_or_badly_written_is_refused},
            {"cents_are_a_json_integer_up_to_the_limit", t_cents_are_a_json_integer_up_to_the_limit},
            {"cents_in_any_other_form_are_refused", t_cents_in_any_other_form_are_refused},
            {"the_new_price_is_shown_with_two_decimals", t_the_new_price_is_shown_with_two_decimals})
