#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

static void open_listed_menu(ctest_t *test) {
    static const uint32_t listed[] = {ASK_BENCH_COCKTAILS, ASK_BENCH_HOT, ASK_BENCH_SOFT, ASK_BENCH_DOOR,
                                      ASK_BENCH_SPECIALS};
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
    for (size_t index = 0; index < sizeof listed / sizeof listed[0]; index++) {
        CHECK(test, ask_bench_category_listed(listed[index]));
    }
}

static bool not_removable(const char *arguments, uint32_t group, uint8_t reason) {
    pos_answered_categories answered = {.group = group, .outcome = POS_OUTCOME_NOT_REMOVABLE, .reason = reason};
    return ask_bench_categories_is(POS_TOOL_REMOVE_CATEGORY, arguments, &answered, NULL);
}

static void t_removing_a_category_with_products_lists_them(ctest_t *test) {
    open_listed_menu(test);
    CHECK(test, not_removable("{\"category\":\"Cocktails\"}", ASK_BENCH_COCKTAILS, POS_REMOVE_HOLDING));
}

static void t_removing_lists_retired_and_deleted_products_but_not_gone_ones(ctest_t *test) {
    pos_key gone = {.key = 7};
    open_listed_menu(test);
    CHECK(test, not_removable("{\"category\":\"Soft drinks\"}", ASK_BENCH_SOFT, POS_REMOVE_HOLDING));
    CHECK(test, ask_bench_fold(POS_ITEM_GONE, &gone, sizeof gone));
    CHECK(test, not_removable("{\"category\":\"12\"}", ASK_BENCH_DOOR, POS_REMOVE_EMPTY));
}

static void t_removing_an_empty_category_says_where_to_delete_it(ctest_t *test) {
    open_listed_menu(test);
    CHECK(test, not_removable("{\"category\":\"specials\"}", ASK_BENCH_SPECIALS, POS_REMOVE_EMPTY));
}

static void t_removing_a_waiting_add_is_refused(ctest_t *test) {
    open_listed_menu(test);
    CHECK(test, ask_bench_category_add(1, 1, "Лятно меню"));
    CHECK(test, not_removable("{\"category\":\"new-1\"}", POS_GROUP_LOCAL + 1u, POS_REMOVE_WAITING_ADD));
}

static void t_removing_a_refused_add_discards_it(ctest_t *test) {
    pos_request_category_discard discard = {.group = POS_GROUP_LOCAL + 1u};
    open_listed_menu(test);
    CHECK(test, ask_bench_category_add(1, 1, "Лятно меню"));
    CHECK(test, ask_bench_category_failed(1, "name taken"));
    CHECK(test, ask_bench_request_is(POS_TOOL_REMOVE_CATEGORY, "{\"category\":\"Лятно меню\"}",
                                     POS_REQUEST_CATEGORY_DISCARD, &discard, sizeof discard));
}

static void t_a_gone_category_is_refused_by_every_tool(ctest_t *test) {
    open_listed_menu(test);
    CHECK(test, ask_bench_category_gone(ASK_BENCH_SPECIALS));
    CHECK(test, not_removable("{\"category\":\"15\"}", ASK_BENCH_SPECIALS, POS_REMOVE_GONE));
}

CTEST_SUITE("pos_ask_remove",
            {"removing_a_category_with_products_lists_them", t_removing_a_category_with_products_lists_them},
            {"removing_lists_retired_and_deleted_products_but_not_gone_ones",
             t_removing_lists_retired_and_deleted_products_but_not_gone_ones},
            {"removing_an_empty_category_says_where_to_delete_it", t_removing_an_empty_category_says_where_to_delete_it},
            {"removing_a_waiting_add_is_refused", t_removing_a_waiting_add_is_refused},
            {"removing_a_refused_add_discards_it", t_removing_a_refused_add_discards_it},
            {"a_gone_category_is_refused_by_every_tool", t_a_gone_category_is_refused_by_every_tool})
