#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

static const char name_rule[] =
    "name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters";
static const char order_rule[] = "order must be a whole number from 0 to 9999";
static const char unknown_category[] = "unknown category; list_categories shows them";

static void open_listed_menu(ctest_t *test) {
    static const uint32_t listed[] = {ASK_BENCH_COCKTAILS, ASK_BENCH_HOT, ASK_BENCH_SOFT, ASK_BENCH_DOOR,
                                      ASK_BENCH_SPECIALS};
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
    for (size_t index = 0; index < sizeof listed / sizeof listed[0]; index++) {
        CHECK(test, ask_bench_category_listed(listed[index]));
    }
}

static void t_add_category_checks_name_then_order(ctest_t *test) {
    uint16_t tool = POS_TOOL_ADD_CATEGORY;
    open_listed_menu(test);
    CHECK(test, ask_bench_refused(tool, "{\"title\":\"Beer\"}", "unknown argument; the arguments are name and order"));
    CHECK(test, ask_bench_refused(tool, "{}", "name is required"));
    CHECK(test, ask_bench_refused(tool, "{\"order\":-1}", "name is required"));
    CHECK(test, ask_bench_refused(tool, "{\"name\":\"\",\"order\":-1}", name_rule));
    CHECK(test, ask_bench_refused(tool, "{\"name\":5}", name_rule));
    CHECK(test, ask_bench_refused(tool, "{\"name\":\"Bad\\u0001name\"}", name_rule));
    CHECK(test, ask_bench_refused(tool, "{\"name\":\"123456789012345678901234567890123456789012345678901234567\"}",
                                  name_rule));
}

static void t_an_order_is_a_whole_number_up_to_the_limit(ctest_t *test) {
    static const char *const refused[] = {"-1", "10000", "1.5", "1.0", "1e2", "\"3\"", "null", "true", "99999"};
    pos_request_category_add add = {.order = 9999, .mask = POS_CATEGORY_FIELD_NAME | POS_CATEGORY_FIELD_ORDER};
    pos_request_category_change change = {.group = ASK_BENCH_COCKTAILS, .mask = POS_CATEGORY_FIELD_ORDER};
    char args[96];
    open_listed_menu(test);
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        (void)snprintf(args, sizeof args, "{\"name\":\"Beer\",\"order\":%s}", refused[index]);
        CHECK(test, ask_bench_refused(POS_TOOL_ADD_CATEGORY, args, order_rule));
        CHECK(test, ask_bench_refused(POS_TOOL_UPDATE_CATEGORY, "{\"category\":\"5\",\"order\":10000}", order_rule));
    }
    ask_bench_copy(add.name, sizeof add.name, "Beer");
    CHECK(test, ask_bench_request_is(POS_TOOL_ADD_CATEGORY, "{\"name\":\"Beer\",\"order\":9999}",
                                     POS_REQUEST_CATEGORY_ADD, &add, sizeof add));
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_CATEGORY, "{\"category\":\"5\",\"order\":0}",
                                     POS_REQUEST_CATEGORY_CHANGE, &change, sizeof change));
}

static void t_update_category_checks_arguments_then_cross_rules_then_lookups(ctest_t *test) {
    uint16_t tool = POS_TOOL_UPDATE_CATEGORY;
    open_listed_menu(test);
    CHECK(test, ask_bench_refused(tool, "{\"group\":\"5\"}", "unknown argument; the arguments are category, name and order"));
    CHECK(test, ask_bench_refused(tool, "{}", "category is required"));
    CHECK(test, ask_bench_refused(tool, "{\"name\":\"Beer\"}", "category is required"));
    CHECK(test, ask_bench_refused(tool, "{\"category\":5,\"name\":\"\"}", "category must be a string"));
    CHECK(test, ask_bench_refused(tool, "{\"category\":\"Nope\",\"name\":\"\"}", name_rule));
    CHECK(test, ask_bench_refused(tool, "{\"category\":\"Nope\",\"name\":\"Beer\",\"order\":-2}", order_rule));
    CHECK(test, ask_bench_refused(tool, "{\"category\":\"Nope\"}", "give at least one of name and order"));
    CHECK(test, ask_bench_refused(tool, "{\"category\":\"Nope\",\"name\":\"Beer\"}", unknown_category));
}

static void t_remove_category_checks_its_one_argument(ctest_t *test) {
    uint16_t tool = POS_TOOL_REMOVE_CATEGORY;
    open_listed_menu(test);
    CHECK(test, ask_bench_refused(tool, "{\"name\":\"Cocktails\"}", "unknown argument; the arguments are category"));
    CHECK(test, ask_bench_refused(tool, "{}", "category is required"));
    CHECK(test, ask_bench_refused(tool, "{\"category\":5}", "category must be a string"));
    CHECK(test, ask_bench_refused(tool, "{\"category\":\"Nope\"}", unknown_category));
}

static void t_a_category_named_like_new_wins_over_the_key(ctest_t *test) {
    pos_answered_categories answered = {.group = POS_GROUP_LOCAL + 2u, .outcome = POS_OUTCOME_NOT_REMOVABLE,
                                        .reason = POS_REMOVE_WAITING_ADD};
    open_listed_menu(test);
    CHECK(test, ask_bench_category_add(1, 1, "Лятно меню"));
    CHECK(test, ask_bench_category_add(2, 2, "new-1"));
    CHECK(test, ask_bench_categories_is(POS_TOOL_REMOVE_CATEGORY, "{\"category\":\"new-1\"}", &answered, NULL));
}

static void t_a_name_and_an_order_go_into_one_change(ctest_t *test) {
    pos_request_category_change change = {.group = ASK_BENCH_HOT, .order = 42,
                                          .mask = POS_CATEGORY_FIELD_NAME | POS_CATEGORY_FIELD_ORDER};
    open_listed_menu(test);
    ask_bench_copy(change.name, sizeof change.name, "Топли напитки");
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_CATEGORY,
                                     "{\"order\":42,\"name\":\" Топли напитки \",\"category\":\"hot DRINKS\"}",
                                     POS_REQUEST_CATEGORY_CHANGE, &change, sizeof change));
    change.order = 0;
    change.mask = POS_CATEGORY_FIELD_NAME;
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_CATEGORY, "{\"name\":\"Топли напитки\",\"category\":\"7\"}",
                                     POS_REQUEST_CATEGORY_CHANGE, &change, sizeof change));
}

static void t_an_add_without_an_order_names_only_the_name(ctest_t *test) {
    pos_request_category_add add = {.mask = POS_CATEGORY_FIELD_NAME};
    open_listed_menu(test);
    ask_bench_copy(add.name, sizeof add.name, "Лятно меню");
    CHECK(test, ask_bench_request_is(POS_TOOL_ADD_CATEGORY, "{\"name\":\"Лятно меню\"}", POS_REQUEST_CATEGORY_ADD,
                                     &add, sizeof add));
}

CTEST_SUITE("pos_ask_category_args",
            {"add_category_checks_name_then_order", t_add_category_checks_name_then_order},
            {"an_order_is_a_whole_number_up_to_the_limit", t_an_order_is_a_whole_number_up_to_the_limit},
            {"update_category_checks_arguments_then_cross_rules_then_lookups",
             t_update_category_checks_arguments_then_cross_rules_then_lookups},
            {"remove_category_checks_its_one_argument", t_remove_category_checks_its_one_argument},
            {"a_category_named_like_new_wins_over_the_key", t_a_category_named_like_new_wins_over_the_key},
            {"a_name_and_an_order_go_into_one_change", t_a_name_and_an_order_go_into_one_change},
            {"an_add_without_an_order_names_only_the_name", t_an_add_without_an_order_names_only_the_name})
