#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

typedef struct {
    uint16_t tool;
    const char *args;
    const char *answer;
} arg_case;

static const char name_rule[] =
    "name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters";
static const char unknown_id[] = "unknown product_id; list_products shows the ids";
static const char unknown_category[] = "unknown category; list_categories shows them";
static const char products_list[] = "unknown argument; the arguments are category, search, include_retired and offset";
static const char add_list[] =
    "unknown argument; the arguments are name, category, price_eur, price_cents, tax_group and unit";

static void check_cases(ctest_t *test, const arg_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, ask_bench_refused(cases[index].tool, cases[index].args, cases[index].answer));
    }
}

static void open_menu(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *test) {
    open_menu(test);
    for (uint16_t tool = 0; tool < POS_TOOLS; tool++) {
        CHECK(test, ask_bench_broken(tool, "[]"));
        CHECK(test, ask_bench_broken(tool, "null"));
        CHECK(test, ask_bench_broken(tool, "\"product_id\""));
    }
}

static void t_missing_arguments_are_an_empty_object(ctest_t *test) {
    pos_answered_categories categories = {.outcome = POS_OUTCOME_READ};
    pos_answered_products products = {.outcome = POS_OUTCOME_READ};
    open_menu(test);
    CHECK(test, ask_bench_categories_is(POS_TOOL_LIST_CATEGORIES, "{}", &categories, NULL));
    CHECK(test, ask_bench_products_is(POS_TOOL_LIST_PRODUCTS, "{}", &products, NULL));
    CHECK(test, ask_bench_refused(POS_TOOL_ADD_PRODUCT, "{}", "name is required"));
}

static void t_an_unknown_argument_lists_the_arguments_in_schema_order(ctest_t *test) {
    const arg_case cases[] = {
        {POS_TOOL_LIST_PRODUCTS, "{\"limit\":3}", products_list},
        {POS_TOOL_LIST_CATEGORIES, "{\"category\":\"5\"}", "unknown argument; this tool takes no arguments"},
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\",\"price\":1}", add_list},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"forbid\":1}",
         "unknown argument; the arguments are product_id, name, category, price_eur and price_cents"},
        {POS_TOOL_REMOVE_PRODUCT, "{\"id\":17}", "unknown argument; the arguments are product_id"},
        {POS_TOOL_RESTORE_PRODUCT, "{\"product_id\":17,\"x\":0}", "unknown argument; the arguments are product_id"},
        {POS_TOOL_GET_PRODUCT_CHANGE, "{\"Product_id\":17}", "unknown argument; the arguments are product_id and offset"},
    };
    open_menu(test);
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_unknown_argument_check_comes_before_any_value_check(ctest_t *test) {
    open_menu(test);
    CHECK(test, ask_bench_refused(POS_TOOL_ADD_PRODUCT, "{\"name\":\"\",\"colour\":1}", add_list));
}

static void t_required_arguments_are_named_when_missing(ctest_t *test) {
    const arg_case cases[] = {
        {POS_TOOL_ADD_PRODUCT, "{}", "name is required"},
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\"}", "category is required"},
        {POS_TOOL_UPDATE_PRODUCT, "{\"name\":\"Tonic\"}", "product_id is required"},
        {POS_TOOL_REMOVE_PRODUCT, "{}", "product_id is required"},
        {POS_TOOL_RESTORE_PRODUCT, "{}", "product_id is required"},
    };
    open_menu(test);
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_arguments_are_checked_in_schema_order(ctest_t *test) {
    const arg_case cases[] = {
        {POS_TOOL_ADD_PRODUCT, "{\"price_eur\":\"x\",\"category\":\"Cocktails\"}", "name is required"},
        {POS_TOOL_ADD_PRODUCT, "{\"unit\":0,\"name\":\"\",\"category\":\"Cocktails\"}", name_rule},
        {POS_TOOL_ADD_PRODUCT, "{\"unit\":0,\"name\":\"Tonic\",\"category\":5}", "category must be a string"},
        {POS_TOOL_ADD_PRODUCT, "{\"unit\":0,\"tax_group\":0,\"name\":\"Tonic\",\"category\":\"5\"}",
         "tax_group must be a positive integer"},
        {POS_TOOL_UPDATE_PRODUCT, "{\"name\":7,\"product_id\":\"x\"}",
         "product_id must be an id from list_products, for example 17 or new-231"},
    };
    open_menu(test);
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_cross_rules_come_after_every_argument(ctest_t *test) {
    const arg_case cases[] = {
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\",\"price_eur\":1,\"price_cents\":-1}",
         "price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR"},
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\",\"price_eur\":1,\"price_cents\":100}",
         "give the price as price_eur or as price_cents, not both"},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"price_eur\":\"1\",\"price_cents\":100}",
         "give the price as price_eur or as price_cents, not both"},
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\"}", "give the price as price_eur or as price_cents"},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17}", "give at least one of name, category, price_eur and price_cents"},
    };
    open_menu(test);
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_lookups_in_the_catalog_come_after_the_cross_rules(ctest_t *test) {
    const arg_case cases[] = {
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"Nope\"}",
         "give the price as price_eur or as price_cents"},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":999}", "give at least one of name, category, price_eur and price_cents"},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":999,\"category\":\"Nope\"}", unknown_id},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"category\":\"Nope\"}", unknown_category},
        {POS_TOOL_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"Nope\",\"price_cents\":1}", unknown_category},
    };
    open_menu(test);
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_name_is_trimmed_text_of_one_to_fifty_six_bytes(ctest_t *test) {
    const arg_case cases[] = {
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":7}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"\"}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\" \\t\\n \"}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin\\u0001tonic\"}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin\\u007ftonic\"}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin\\u0000\"}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT,
         "{\"product_id\":17,\"name\":\"12345678901234567890123456789012345678901234567890123456X\"}", name_rule},
        {POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"абвгдежзийклмнопрстуфхцчшщъью\"}", name_rule},
    };
    open_menu(test);
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_name_at_the_limit_is_accepted_after_trimming(ctest_t *test) {
    static const char cyrillic[] = "абвгдежзийклмнопрстуфхцчшщъь";
    static const char latin[] = "12345678901234567890123456789012345678901234567890123456";
    pos_request_change change = {.key = 1, .mask = POS_FIELD_NAME};
    open_menu(test);
    ask_bench_copy(change.name, sizeof change.name, cyrillic);
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT,
                                     "{\"product_id\":17,\"name\":\"  абвгдежзийклмнопрстуфхцчшщъь\\t\"}",
                                     POS_REQUEST_CHANGE, &change, sizeof change));
    change.key = 2;
    memcpy(change.name, latin, sizeof change.name);
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT,
                                     "{\"product_id\":18,\"name\":\"12345678901234567890123456789012345678901234567890123456\"}",
                                     POS_REQUEST_CHANGE, &change, sizeof change));
}

CTEST_SUITE("pos_ask_args",
            {"arguments_that_are_not_an_object_are_refused", t_arguments_that_are_not_an_object_are_refused},
            {"missing_arguments_are_an_empty_object", t_missing_arguments_are_an_empty_object},
            {"an_unknown_argument_lists_the_arguments_in_schema_order",
             t_an_unknown_argument_lists_the_arguments_in_schema_order},
            {"the_unknown_argument_check_comes_before_any_value_check",
             t_the_unknown_argument_check_comes_before_any_value_check},
            {"required_arguments_are_named_when_missing", t_required_arguments_are_named_when_missing},
            {"arguments_are_checked_in_schema_order", t_arguments_are_checked_in_schema_order},
            {"cross_rules_come_after_every_argument", t_cross_rules_come_after_every_argument},
            {"lookups_in_the_catalog_come_after_the_cross_rules", t_lookups_in_the_catalog_come_after_the_cross_rules},
            {"a_name_is_trimmed_text_of_one_to_fifty_six_bytes", t_a_name_is_trimmed_text_of_one_to_fifty_six_bytes},
            {"a_name_at_the_limit_is_accepted_after_trimming", t_a_name_at_the_limit_is_accepted_after_trimming})
