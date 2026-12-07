#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

static const char id_rule[] = "product_id must be an id from list_products, for example 17 or new-231";
static const char unknown_id[] = "unknown product_id; list_products shows the ids";
static const char unknown_category[] = "unknown category; list_categories shows them";

static void open_menu(ctest_t *test) {
    CHECK(test, pos_ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
}

static bool lists_group(const char *arguments, uint32_t group) {
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ, .group = group};
    return ask_bench_products_is(POS_TOOL_LIST_PRODUCTS, arguments, &answered, NULL);
}

static bool shows_key(const char *arguments, uint32_t key) {
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ, .key = key};
    return ask_bench_products_is(POS_TOOL_GET_PRODUCT_CHANGE, arguments, &answered, NULL);
}

static void t_a_product_id_is_a_pos_id_or_new_and_a_key(ctest_t *test) {
    static const char *const refused[] = {
        "\"017\"",      "\"0\"",       "0",          "-1",    "1.5",         "1e1",  "\"new-\"",
        "\"new-0\"",    "\"new-07\"",  "\"4294967296\"", "4294967296", "\"17a\"", "\" 17\"", "true",
        "\"NEW-1\"",    "\"new-12345678901\"", "{}", "[17]",  "\"\""};
    char args[64];
    open_menu(test);
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        (void)snprintf(args, sizeof args, "{\"product_id\":%s}", refused[index]);
        CHECK(test, pos_ask_bench_refused(POS_TOOL_GET_PRODUCT_CHANGE, args, id_rule));
    }
}

static void t_every_product_id_form_finds_the_product(ctest_t *test) {
    open_menu(test);
    CHECK(test, shows_key("{\"product_id\":17}", 1));
    CHECK(test, shows_key("{\"product_id\":\"17\"}", 1));
    CHECK(test, shows_key("{\"product_id\":\"new-1\"}", 1));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_GET_PRODUCT_CHANGE, "{\"product_id\":4294967295}", unknown_id));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-4294967295\"}", unknown_id));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_REMOVE_PRODUCT, "{\"product_id\":\"99\"}", unknown_id));
}

static void t_a_category_is_found_by_folded_name_then_by_number(ctest_t *test) {
    open_menu(test);
    CHECK(test, lists_group("{\"category\":\"Hot drinks\"}", ASK_BENCH_HOT));
    CHECK(test, lists_group("{\"category\":\"HOT DRINKS\"}", ASK_BENCH_HOT));
    CHECK(test, lists_group("{\"category\":\"7\"}", ASK_BENCH_HOT));
    CHECK(test, lists_group("{\"category\":\"вХОД\"}", ASK_BENCH_DOOR));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, "{\"category\":\"Hot drinks \"}", unknown_category));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, "{\"category\":\"8\"}", unknown_category));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, "{\"category\":\"0\"}", unknown_category));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, "{\"category\":\"12345678901\"}", unknown_category));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, "{\"category\":7}", "category must be a string"));
}

static void t_a_category_named_like_a_number_wins_over_the_number(ctest_t *test) {
    open_menu(test);
    CHECK(test, ask_bench_group(44, "5"));
    CHECK(test, ask_bench_item(50, 100, 44, "Tonic water"));
    CHECK(test, lists_group("{\"category\":\"5\"}", 44));
}

static void t_a_category_number_may_have_leading_zeros(ctest_t *test) {
    open_menu(test);
    CHECK(test, lists_group("{\"category\":\"007\"}", ASK_BENCH_HOT));
    CHECK(test, lists_group("{\"category\":\"0000000012\"}", ASK_BENCH_DOOR));
}

static void t_a_category_is_named_by_name_then_new_key_then_number(ctest_t *test) {
    static const char *const unknown[] = {"new-01", "new-0", "new-", "new-2", "new-12345678901", "2147483649", "NEW-1"};
    char args[64];
    open_menu(test);
    CHECK(test, ask_bench_category_add(1, 1, "Лятно меню"));
    CHECK(test, lists_group("{\"category\":\"лятно МЕНЮ\"}", POS_GROUP_LOCAL + 1u));
    CHECK(test, lists_group("{\"category\":\"new-1\"}", POS_GROUP_LOCAL + 1u));
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        (void)snprintf(args, sizeof args, "{\"category\":\"%s\"}", unknown[index]);
        CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, args, unknown_category));
    }
}

static void t_a_local_group_number_is_not_a_category_number(ctest_t *test) {
    char args[64];
    open_menu(test);
    CHECK(test, ask_bench_category_add(1, 1, "Лятно меню"));
    (void)snprintf(args, sizeof args, "{\"category\":\"%u\"}", (unsigned)(POS_GROUP_LOCAL + 1u));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, args, unknown_category));
}

static void t_a_gone_category_is_found_by_number_but_not_by_name(ctest_t *test) {
    open_menu(test);
    CHECK(test, ask_bench_category_gone(ASK_BENCH_SPECIALS));
    CHECK(test, pos_ask_bench_refused(POS_TOOL_LIST_PRODUCTS, "{\"category\":\"Specials\"}", unknown_category));
    CHECK(test, lists_group("{\"category\":\"15\"}", ASK_BENCH_SPECIALS));
}

static void t_the_list_carries_search_retired_and_offset(ctest_t *test) {
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ, .group = ASK_BENCH_SOFT, .include_retired = 1,
                                      .offset = 512};
    open_menu(test);
    CHECK(test, ask_bench_products_is(POS_TOOL_LIST_PRODUCTS,
                                      "{\"offset\":512,\"search\":\"  Лим \",\"include_retired\":true,"
                                      "\"category\":\"soft drinks\"}",
                                      &answered, "Лим"));
}

static void t_a_search_of_fifty_six_bytes_is_kept(ctest_t *test) {
    static const char search[] = "12345678901234567890123456789012345678901234567890123456";
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ};
    open_menu(test);
    CHECK(test, ask_bench_products_is(POS_TOOL_LIST_PRODUCTS,
                                      "{\"search\":\" 12345678901234567890123456789012345678901234567890123456\\n\"}",
                                      &answered, search));
}

static void t_a_product_change_carries_its_offset(ctest_t *test) {
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ, .offset = 256};
    open_menu(test);
    CHECK(test, ask_bench_products_is(POS_TOOL_GET_PRODUCT_CHANGE, "{\"offset\":256}", &answered, NULL));
    answered.key = 3;
    answered.offset = 9;
    CHECK(test, ask_bench_products_is(POS_TOOL_GET_PRODUCT_CHANGE, "{\"offset\":9,\"product_id\":\"22\"}", &answered,
                                      NULL));
}

CTEST_SUITE("pos_ask_lookup",
            {"a_product_id_is_a_pos_id_or_new_and_a_key", t_a_product_id_is_a_pos_id_or_new_and_a_key},
            {"every_product_id_form_finds_the_product", t_every_product_id_form_finds_the_product},
            {"a_category_is_found_by_folded_name_then_by_number", t_a_category_is_found_by_folded_name_then_by_number},
            {"a_category_named_like_a_number_wins_over_the_number",
             t_a_category_named_like_a_number_wins_over_the_number},
            {"a_category_number_may_have_leading_zeros", t_a_category_number_may_have_leading_zeros},
            {"a_category_is_named_by_name_then_new_key_then_number",
             t_a_category_is_named_by_name_then_new_key_then_number},
            {"a_local_group_number_is_not_a_category_number", t_a_local_group_number_is_not_a_category_number},
            {"a_gone_category_is_found_by_number_but_not_by_name", t_a_gone_category_is_found_by_number_but_not_by_name},
            {"the_list_carries_search_retired_and_offset", t_the_list_carries_search_retired_and_offset},
            {"a_search_of_fifty_six_bytes_is_kept", t_a_search_of_fifty_six_bytes_is_kept},
            {"a_product_change_carries_its_offset", t_a_product_change_carries_its_offset})
