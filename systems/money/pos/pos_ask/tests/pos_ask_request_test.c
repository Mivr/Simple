#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

static void open_menu(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_menu_of_old_fixture());
}

static void t_search_include_retired_and_offset_are_checked(ctest_t *test) {
    uint16_t list = POS_TOOL_LIST_PRODUCTS;
    uint16_t changes = POS_TOOL_GET_PRODUCT_CHANGE;
    open_menu(test);
    CHECK(test, ask_bench_refused(list, "{\"search\":7}", "search must be 1 to 56 bytes of text"));
    CHECK(test, ask_bench_refused(list, "{\"search\":\"\"}", "search must be 1 to 56 bytes of text"));
    CHECK(test, ask_bench_refused(list, "{\"search\":\"  \"}", "search must be 1 to 56 bytes of text"));
    CHECK(test, ask_bench_refused(list, "{\"search\":\"12345678901234567890123456789012345678901234567890123456X\"}",
                                  "search must be 1 to 56 bytes of text"));
    CHECK(test, ask_bench_refused(list, "{\"include_retired\":1}", "include_retired must be true or false"));
    CHECK(test, ask_bench_refused(list, "{\"include_retired\":\"true\"}", "include_retired must be true or false"));
    CHECK(test, ask_bench_refused(list, "{\"offset\":-1}", "offset must be a whole number from 0 to 512"));
    CHECK(test, ask_bench_refused(list, "{\"offset\":513}", "offset must be a whole number from 0 to 512"));
    CHECK(test, ask_bench_refused(list, "{\"offset\":1.0}", "offset must be a whole number from 0 to 512"));
    CHECK(test, ask_bench_refused(changes, "{\"offset\":257}", "offset must be a whole number from 0 to 256"));
    CHECK(test, ask_bench_refused(changes, "{\"offset\":\"1\"}", "offset must be a whole number from 0 to 256"));
}

static void t_tax_group_and_unit_are_positive_integers(ctest_t *test) {
    static const char base[] = "{\"name\":\"Tonic\",\"category\":\"Soft drinks\",\"price_cents\":100,";
    static const char *const refused[] = {"0", "-1", "\"2\"", "1.0", "4294967296", "null"};
    char args[128];
    open_menu(test);
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        (void)snprintf(args, sizeof args, "%s\"tax_group\":%s}", base, refused[index]);
        CHECK(test, ask_bench_refused(POS_TOOL_ADD_PRODUCT, args, "tax_group must be a positive integer"));
        (void)snprintf(args, sizeof args, "%s\"unit\":%s}", base, refused[index]);
        CHECK(test, ask_bench_refused(POS_TOOL_ADD_PRODUCT, args, "unit must be a positive integer"));
    }
}

static void t_an_add_carries_price_category_and_defaults(ctest_t *test) {
    pos_request_add add = {.price_cents = 450, .group = ASK_BENCH_SOFT};
    open_menu(test);
    ask_bench_copy(add.name, sizeof add.name, "Tonic");
    CHECK(test, ask_bench_request_is(POS_TOOL_ADD_PRODUCT,
                                     "{\"name\":\" Tonic \",\"category\":\"Soft drinks\",\"price_eur\":\"4.5\"}",
                                     POS_REQUEST_ADD, &add, sizeof add));
    add.tax_group = 4294967295u;
    add.unit = 3;
    add.price_cents = 0;
    CHECK(test, ask_bench_request_is(POS_TOOL_ADD_PRODUCT,
                                     "{\"unit\":3,\"tax_group\":4294967295,\"price_cents\":0,\"name\":\"Tonic\","
                                     "\"category\":\"9\"}",
                                     POS_REQUEST_ADD, &add, sizeof add));
}

static void t_an_add_may_name_a_category_still_waiting(ctest_t *test) {
    pos_request_add add = {.price_cents = 300, .group = POS_GROUP_LOCAL + 1u, .tax_group = 2, .unit = 1};
    open_menu(test);
    CHECK(test, ask_bench_category_add(1, 1, "Лятно меню"));
    ask_bench_copy(add.name, sizeof add.name, "Ледена вода");
    CHECK(test, ask_bench_request_is(POS_TOOL_ADD_PRODUCT,
                                     "{\"name\":\"Ледена вода\",\"category\":\"new-1\",\"price_cents\":300,"
                                     "\"tax_group\":2,\"unit\":1}",
                                     POS_REQUEST_ADD, &add, sizeof add));
}

static void t_an_update_names_each_field_it_changes(ctest_t *test) {
    pos_request_change change = {.key = 4, .mask = POS_FIELD_NAME | POS_FIELD_GROUP | POS_FIELD_PRICE,
                                 .price_cents = 300, .group = ASK_BENCH_DOOR};
    open_menu(test);
    ask_bench_copy(change.name, sizeof change.name, "Latte");
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT,
                                     "{\"product_id\":\"new-4\",\"name\":\"Latte\",\"category\":\"вход\","
                                     "\"price_cents\":300}",
                                     POS_REQUEST_CHANGE, &change, sizeof change));
    change = (pos_request_change){.key = 4, .mask = POS_FIELD_GROUP, .group = ASK_BENCH_HOT};
    CHECK(test, ask_bench_request_is(POS_TOOL_UPDATE_PRODUCT, "{\"product_id\":23,\"category\":\"Hot drinks\"}",
                                     POS_REQUEST_CHANGE, &change, sizeof change));
}

static void t_remove_and_restore_ask_the_sales_field(ctest_t *test) {
    pos_request_change change = {.key = 6, .mask = POS_FIELD_SALES, .forbid = 1};
    open_menu(test);
    CHECK(test, ask_bench_request_is(POS_TOOL_REMOVE_PRODUCT, "{\"product_id\":31}", POS_REQUEST_CHANGE, &change,
                                     sizeof change));
    change.forbid = 0;
    CHECK(test, ask_bench_request_is(POS_TOOL_RESTORE_PRODUCT, "{\"product_id\":\"new-6\"}", POS_REQUEST_CHANGE,
                                     &change, sizeof change));
}

CTEST_SUITE("pos_ask_request",
            {"search_include_retired_and_offset_are_checked", t_search_include_retired_and_offset_are_checked},
            {"tax_group_and_unit_are_positive_integers", t_tax_group_and_unit_are_positive_integers},
            {"an_add_carries_price_category_and_defaults", t_an_add_carries_price_category_and_defaults},
            {"an_add_may_name_a_category_still_waiting", t_an_add_may_name_a_category_still_waiting},
            {"an_update_names_each_field_it_changes", t_an_update_names_each_field_it_changes},
            {"remove_and_restore_ask_the_sales_field", t_remove_and_restore_ask_the_sales_field})
