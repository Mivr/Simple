#include "ctest/ctest.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char name_rule[] =
    "name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters";
static const char id_rule[] = "product_id must be an id from list_products, for example 17 or new-231";
static const char unknown_id[] = "unknown product_id; list_products shows the ids";
static const char unknown_category[] = "unknown category; list_categories shows them";

static void expect_error(ctest_t *t, unsigned tool, const char *args, const char *text) {
    size_t logged = ptfx_logged();
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
    CHECK_EQ_U64(t, ptfx_logged(), logged);
}

static void open_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_arguments_that_are_not_an_object_are_refused(ctest_t *t) {
    unsigned tool;
    open_menu(t);
    for (tool = 0; tool < PTFX_TOOLS; tool++) {
        expect_error(t, tool, "[]", "arguments must be an object");
        expect_error(t, tool, "null", "arguments must be an object");
        expect_error(t, tool, "\"product_id\"", "arguments must be an object");
    }
}

static void t_missing_arguments_are_an_empty_object(ctest_t *t) {
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, !ptfx_error());
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, NULL));
    CHECK(t, !ptfx_error());
    expect_error(t, PTFX_ADD_PRODUCT, NULL, "name is required");
}

static void t_an_unknown_argument_lists_the_arguments_in_schema_order(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"limit\":3}",
                 "unknown argument; the arguments are category, search, include_retired and offset");
    expect_error(t, PTFX_LIST_CATEGORIES, "{\"category\":\"5\"}", "unknown argument; this tool takes no arguments");
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"price\":1}",
                 "unknown argument; the arguments are name, category, price_eur, price_cents, tax_group and unit");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"forbid\":1}",
                 "unknown argument; the arguments are product_id, name, category, price_eur and price_cents");
    expect_error(t, PTFX_REMOVE_PRODUCT, "{\"id\":17}", "unknown argument; the arguments are product_id");
    expect_error(t, PTFX_RESTORE_PRODUCT, "{\"product_id\":17,\"x\":0}",
                 "unknown argument; the arguments are product_id");
    expect_error(t, PTFX_GET_PRODUCT_CHANGE, "{\"Product_id\":17}",
                 "unknown argument; the arguments are product_id and offset");
}

static void t_the_unknown_argument_check_comes_before_any_value_check(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"\",\"colour\":1}",
                 "unknown argument; the arguments are name, category, price_eur, price_cents, tax_group and unit");
}

static void t_required_arguments_are_named_when_missing(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_ADD_PRODUCT, "{}", "name is required");
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\"}", "category is required");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"name\":\"Tonic\"}", "product_id is required");
    expect_error(t, PTFX_REMOVE_PRODUCT, "{}", "product_id is required");
    expect_error(t, PTFX_RESTORE_PRODUCT, "{}", "product_id is required");
}

static void t_arguments_are_checked_in_schema_order(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_ADD_PRODUCT, "{\"price_eur\":\"x\",\"category\":\"Cocktails\"}", "name is required");
    expect_error(t, PTFX_ADD_PRODUCT, "{\"unit\":0,\"name\":\"\",\"category\":\"Cocktails\"}", name_rule);
    expect_error(t, PTFX_ADD_PRODUCT, "{\"unit\":0,\"name\":\"Tonic\",\"category\":5}", "category must be a string");
    expect_error(t, PTFX_ADD_PRODUCT, "{\"unit\":0,\"tax_group\":0,\"name\":\"Tonic\",\"category\":\"5\"}",
                 "tax_group must be a positive integer");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"name\":7,\"product_id\":\"x\"}", id_rule);
}

static void t_cross_rules_come_after_every_argument(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\",\"price_eur\":1,\"price_cents\":-1}",
                 "price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR");
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\",\"price_eur\":1,\"price_cents\":100}",
                 "give the price as price_eur or as price_cents, not both");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"price_eur\":\"1\",\"price_cents\":100}",
                 "give the price as price_eur or as price_cents, not both");
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\"}",
                 "give the price as price_eur or as price_cents");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17}",
                 "give at least one of name, category, price_eur and price_cents");
}

static void t_lookups_in_the_catalog_come_after_the_cross_rules(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"Nope\"}",
                 "give the price as price_eur or as price_cents");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":999}",
                 "give at least one of name, category, price_eur and price_cents");
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":999,\"category\":\"Nope\"}", unknown_id);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"category\":\"Nope\"}", unknown_category);
    expect_error(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"Nope\",\"price_cents\":1}",
                 unknown_category);
}

static void t_a_name_is_trimmed_text_of_one_to_fifty_six_bytes(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":7}", name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"\"}", name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\" \\t\\n \"}", name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin\\u0001tonic\"}", name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin\\u007ftonic\"}", name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin\\u0000\"}", name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT,
                 "{\"product_id\":17,\"name\":\"12345678901234567890123456789012345678901234567890123456X\"}",
                 name_rule);
    expect_error(t, PTFX_UPDATE_PRODUCT,
                 "{\"product_id\":17,\"name\":\"абвгдежзийклмнопрстуфхцчшщъью\"}", name_rule);
}

static void t_a_name_at_the_limit_is_accepted_after_trimming(ctest_t *t) {
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT,
                       "{\"product_id\":17,\"name\":\"  абвгдежзийклмнопрстуфхцчшщъь\\t\"}"));
    CHECK_EQ_STR(t, ptfx_text(),
                 "Requested; not yet on the POS.\n"
                 "17 | абвгдежзийклмнопрстуфхцчшщъь | 6.50 EUR | Cocktails | on sale | change waiting");
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT,
                       "{\"product_id\":18,\"name\":\"12345678901234567890123456789012345678901234567890123456\"}"));
    CHECK(t, !ptfx_error());
}

static void t_a_product_id_is_a_pos_id_or_new_and_a_key(ctest_t *t) {
    static const char *const refused[] = {
        "\"017\"",  "\"0\"",          "0",      "-1",     "1.5",       "1e1",    "\"new-\"",    "\"new-0\"",
        "\"new-07\"", "\"4294967296\"", "4294967296", "\"17a\"", "\" 17\"", "true", "\"NEW-1\"", "\"new-12345678901\"",
        "{}",       "[17]",           "\"\""};
    unsigned index;
    char args[64];
    open_menu(t);
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        core_buf_t text;
        CHECK(t, core_buf_init(&text, args, sizeof args));
        core_buf_put_str(&text, core_str_from_cstr("{\"product_id\":"));
        core_buf_put_str(&text, core_str_from_cstr(refused[index]));
        core_buf_put_char(&text, '}');
        expect_error(t, PTFX_GET_PRODUCT_CHANGE, core_buf_cstr(&text), id_rule);
    }
}

static void t_every_product_id_form_finds_the_product(ctest_t *t) {
    static const char line[] = "17: no change waiting.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS";
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":17}"));
    CHECK_EQ_STR(t, ptfx_text(), line);
    CHECK(t, ptfx_call(PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"17\"}"));
    CHECK_EQ_STR(t, ptfx_text(), line);
    CHECK(t, ptfx_call(PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-1\"}"));
    CHECK_EQ_STR(t, ptfx_text(), line);
    expect_error(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":4294967295}", unknown_id);
    expect_error(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-4294967295\"}", unknown_id);
    expect_error(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":\"99\"}", unknown_id);
}

static void t_a_category_is_found_by_folded_name_then_by_number(ctest_t *t) {
    static const char hot[] = "2 products.\n23 | Cappuccino | 2.80 EUR | Hot drinks | on sale | on the POS\n"
                              "22 | Espresso | 2.00 EUR | Hot drinks | on sale | on the POS";
    static const char door[] = "1 product.\n40 | Вход вечер | 10.00 EUR | Вход | on sale | on the POS";
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"Hot drinks\"}"));
    CHECK_EQ_STR(t, ptfx_text(), hot);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"HOT DRINKS\"}"));
    CHECK_EQ_STR(t, ptfx_text(), hot);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"7\"}"));
    CHECK_EQ_STR(t, ptfx_text(), hot);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"вХОД\"}"));
    CHECK_EQ_STR(t, ptfx_text(), door);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"Hot drinks \"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"8\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"0\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":\"12345678901\"}", unknown_category);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"category\":7}", "category must be a string");
}

static void t_a_category_named_like_a_number_wins_over_the_number(ctest_t *t) {
    open_menu(t);
    ptfx_group(44, "5");
    ptfx_item(50, 100, 44, "Tonic water");
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"category\":\"5\"}"));
    CHECK_EQ_STR(t, ptfx_text(), "1 product.\n50 | Tonic water | 1.00 EUR | 5 | on sale | on the POS");
}

static void t_search_include_retired_and_offset_are_checked(ctest_t *t) {
    open_menu(t);
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"search\":7}", "search must be 1 to 56 bytes of text");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"search\":\"\"}", "search must be 1 to 56 bytes of text");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"search\":\"  \"}", "search must be 1 to 56 bytes of text");
    expect_error(t, PTFX_LIST_PRODUCTS,
                 "{\"search\":\"12345678901234567890123456789012345678901234567890123456X\"}",
                 "search must be 1 to 56 bytes of text");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"include_retired\":1}", "include_retired must be true or false");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"include_retired\":\"true\"}", "include_retired must be true or false");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"offset\":-1}", "offset must be a whole number from 0 to 512");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"offset\":513}", "offset must be a whole number from 0 to 512");
    expect_error(t, PTFX_LIST_PRODUCTS, "{\"offset\":1.0}", "offset must be a whole number from 0 to 512");
    expect_error(t, PTFX_GET_PRODUCT_CHANGE, "{\"offset\":257}", "offset must be a whole number from 0 to 256");
    expect_error(t, PTFX_GET_PRODUCT_CHANGE, "{\"offset\":\"1\"}", "offset must be a whole number from 0 to 256");
}

static void t_tax_group_and_unit_are_positive_integers(ctest_t *t) {
    static const char base[] = "{\"name\":\"Tonic\",\"category\":\"Soft drinks\",\"price_cents\":100,";
    static const char *const refused[] = {"0", "-1", "\"2\"", "1.0", "4294967296", "null"};
    unsigned index;
    char storage[128];
    open_menu(t);
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        core_buf_t text;
        CHECK(t, core_buf_init(&text, storage, sizeof storage));
        core_buf_put_str(&text, core_str_from_cstr(base));
        core_buf_put_str(&text, core_str_from_cstr("\"tax_group\":"));
        core_buf_put_str(&text, core_str_from_cstr(refused[index]));
        core_buf_put_char(&text, '}');
        expect_error(t, PTFX_ADD_PRODUCT, core_buf_cstr(&text), "tax_group must be a positive integer");
        CHECK(t, core_buf_init(&text, storage, sizeof storage));
        core_buf_put_str(&text, core_str_from_cstr(base));
        core_buf_put_str(&text, core_str_from_cstr("\"unit\":"));
        core_buf_put_str(&text, core_str_from_cstr(refused[index]));
        core_buf_put_char(&text, '}');
        expect_error(t, PTFX_ADD_PRODUCT, core_buf_cstr(&text), "unit must be a positive integer");
    }
}

CTEST_SUITE("postool_args",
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
            {"a_name_at_the_limit_is_accepted_after_trimming", t_a_name_at_the_limit_is_accepted_after_trimming},
            {"a_product_id_is_a_pos_id_or_new_and_a_key", t_a_product_id_is_a_pos_id_or_new_and_a_key},
            {"every_product_id_form_finds_the_product", t_every_product_id_form_finds_the_product},
            {"a_category_is_found_by_folded_name_then_by_number", t_a_category_is_found_by_folded_name_then_by_number},
            {"a_category_named_like_a_number_wins_over_the_number",
             t_a_category_named_like_a_number_wins_over_the_number},
            {"search_include_retired_and_offset_are_checked", t_search_include_retired_and_offset_are_checked},
            {"tax_group_and_unit_are_positive_integers", t_tax_group_and_unit_are_positive_integers})
