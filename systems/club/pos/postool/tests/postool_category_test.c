#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char cocktails[] =
    "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS";
static const char hot[] =
    "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS";
static const char soft[] =
    "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS";
static const char specials[] = "15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | "
                               "empty";
static const char door[] = "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | "
                           "stand Door printer | on the POS";
static const char summer_waiting[] =
    "new-1 | Лятно меню | 0 on sale, 0 retired | no defaults | order 12 | no stand | change waiting | empty";
static const char add_summer[] = "{\"name\":\"Лятно меню\",\"order\":12}";
static const char water_into_summer[] =
    "{\"name\":\"Ледена вода\",\"category\":\"new-1\",\"price_cents\":300,\"tax_group\":2,\"unit\":1}";

static char storage[4096];

static void expect(ctest_t *t, unsigned tool, const char *args, const char *text) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, !ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
}

static void expect_lines(ctest_t *t, unsigned tool, const char *args, const char *const *lines, size_t count) {
    core_buf_t text;
    size_t index;
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    for (index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&text, '\n');
        core_buf_put_str(&text, core_str_from_cstr(lines[index]));
    }
    expect(t, tool, args, core_buf_cstr(&text));
}

static void open_listed_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    ptfx_list_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_the_group_list_fills_order_stand_and_sync(ctest_t *t) {
    const char *const lines[] = {"5 categories.", cocktails, hot, soft, specials, door};
    open_listed_menu(t);
    expect_lines(t, PTFX_LIST_CATEGORIES, NULL, lines, 6);
}

static void t_a_listed_category_without_products_is_marked_empty(ctest_t *t) {
    const char *const lines[] = {
        "6 categories.", cocktails, hot,
        "20 | Snacks | 0 on sale, 0 retired | no defaults | order 0 | no stand | on the POS | empty", soft, specials,
        door};
    open_listed_menu(t);
    ptfx_category(20, PTFX_SPECIALS, 0, "Snacks");
    ptfx_categories_complete(20, 6);
    expect_lines(t, PTFX_LIST_CATEGORIES, NULL, lines, 7);
}

static void t_deleted_products_are_counted_and_gone_ones_are_not(ctest_t *t) {
    pos_put_item_t deleted = ptfx_put_of(70, 300, PTFX_SPECIALS);
    open_listed_menu(t);
    deleted.status = POS_STATUS_DELETED;
    ptfx_put(&deleted, "Old punch");
    ptfx_item(80, 350, PTFX_SPECIALS, "Summer punch");
    ptfx_pull_complete(75, 1);
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()),
                           core_str_from_cstr("\n15 | Specials | 0 on sale, 0 retired, 1 deleted on the POS | "
                                              "no defaults | order 9 | no stand | on the POS\n")) != CORE_NPOS);
}

static void t_categories_gone_from_the_pos_are_not_listed(ctest_t *t) {
    const char *const lines[] = {"3 categories.", cocktails, hot, soft};
    CHECK(t, ptfx_open());
    ptfx_menu();
    ptfx_category(PTFX_COCKTAILS, 0, 3, "Cocktails");
    ptfx_category(PTFX_HOT, PTFX_COCKTAILS, 4, "Hot drinks");
    ptfx_category(PTFX_SOFT, PTFX_HOT, 5, "Soft drinks");
    ptfx_categories_complete(PTFX_SOFT, 3);
    expect_lines(t, PTFX_LIST_CATEGORIES, NULL, lines, 4);
}

static void t_an_add_is_requested_and_numbered_new(ctest_t *t) {
    const char *const lines[] = {"6 categories.", cocktails, hot, soft, specials, door, summer_waiting};
    open_listed_menu(t);
    expect(t, PTFX_ADD_CATEGORY, add_summer, "Requested; not yet on the POS.\nnew-1 | Лятно меню | 0 on sale, 0 retired | "
                                             "no defaults | order 12 | no stand | change waiting | empty");
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_CATEGORY_CHANGE_SET);
    expect_lines(t, PTFX_LIST_CATEGORIES, NULL, lines, 7);
    expect(t, PTFX_ADD_CATEGORY, "{\"name\":\"Закуски\"}",
           "Requested; not yet on the POS.\nnew-2 | Закуски | 0 on sale, 0 retired | no defaults | order 0 | "
           "no stand | change waiting | empty");
}

static void t_an_add_on_an_empty_mirror_is_listed(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect(t, PTFX_ADD_CATEGORY, "{\"name\":\"Specials\"}",
           "Requested; not yet on the POS.\nnew-1 | Specials | 0 on sale, 0 retired | no defaults | order 0 | "
           "no stand | change waiting | empty");
    expect(t, PTFX_LIST_CATEGORIES, NULL,
           "1 category.\nnew-1 | Specials | 0 on sale, 0 retired | no defaults | order 0 | no stand | "
           "change waiting | empty");
}

static void t_an_applied_add_takes_the_pos_id_and_keeps_new_working(ctest_t *t) {
    static const char applied[] =
        "31 | Лятно меню | 1 on sale, 0 retired | no defaults | order - | stand - | -";
    static const char listed[] =
        "31 | Лятно меню | 1 on sale, 0 retired | no defaults | order 12 | no stand | on the POS";
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    CHECK(t, ptfx_call(PTFX_ADD_PRODUCT, water_into_summer));
    ptfx_category_done(1, 1, 31);
    CHECK_EQ_U64(t, ptfx_failures(), 0);
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()), core_str_from_cstr(applied)) != CORE_NPOS);
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"new-1\"}",
           "1 product.\nnew-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting");
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"31\"}",
           "1 product.\nnew-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}",
           "new-8: change waiting.\nRequested: add with name \"Ледена вода\", category Лятно меню, price 3.00 EUR, "
           "tax group 2, unit 1, inventory number CLUB-8.\nnew-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | "
           "change waiting");
    ptfx_category(31, PTFX_SPECIALS, 12, "Лятно меню");
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()), core_str_from_cstr(listed)) != CORE_NPOS);
}

static void t_a_product_can_be_added_into_a_waiting_category(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    expect(t, PTFX_ADD_PRODUCT, water_into_summer, "Requested; not yet on the POS.\nnew-8 | Ледена вода | 3.00 EUR | "
                                                   "Лятно меню | on sale | change waiting");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}",
           "new-8: change waiting until category new-1 is on the POS.\nRequested: add with name \"Ледена вода\", "
           "category Лятно меню, price 3.00 EUR, tax group 2, unit 1, inventory number CLUB-8.\n"
           "new-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting");
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL,
           "1 change: 1 waiting, 0 failed.\nCategory changes: 1 waiting, 0 failed; list_categories shows them.\n"
           "new-8 | waiting | add with name \"Ледена вода\", category Лятно меню, price 3.00 EUR, tax group 2, unit 1, "
           "inventory number CLUB-8");
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"ЛЯТНО меню\"}", "1 product.\nnew-8 | Ледена вода | 3.00 EUR | "
                                                                  "Лятно меню | on sale | change waiting");
}

static void t_a_product_can_be_moved_into_a_waiting_category(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"category\":\"new-1\"}",
           "Requested; not yet on the POS.\n17 | Gin tonic | 6.50 EUR | Лятно меню | on sale | change waiting");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":17}",
           "17: change waiting until category new-1 is on the POS.\nRequested: category Лятно меню.\n"
           "17 | Gin tonic | 6.50 EUR | Лятно меню | on sale | change waiting");
}

static void t_a_product_waiting_for_a_refused_category_says_why(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    CHECK(t, ptfx_call(PTFX_ADD_PRODUCT, water_into_summer));
    ptfx_category_refused(1, 1, "Group name refused");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}",
           "new-8: change waiting; category new-1 was not added to the POS: Group name refused\nRequested: add with "
           "name \"Ледена вода\", category Лятно меню, price 3.00 EUR, tax group 2, unit 1, inventory number CLUB-8.\n"
           "new-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting");
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL,
           "1 change: 1 waiting, 0 failed.\nCategory changes: 0 waiting, 1 failed; list_categories shows them.\n"
           "new-8 | waiting | add with name \"Ледена вода\", category Лятно меню, price 3.00 EUR, tax group 2, unit 1, "
           "inventory number CLUB-8");
}

static void t_only_category_changes_have_their_own_first_line(ctest_t *t) {
    open_listed_menu(t);
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL, "0 changes: nothing is waiting for the POS.");
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL, "0 changes: no product change is waiting for the POS.\n"
                                             "Category changes: 1 waiting, 0 failed; list_categories shows them.");
}

static void t_a_rename_waits_and_shows_on_product_lines(ctest_t *t) {
    open_listed_menu(t);
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"cocktails\",\"name\":\"House cocktails\"}",
           "Requested; not yet on the POS.\n5 | House cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 "
           "| order 3 | no stand | change waiting");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"gin\"}",
           "1 product.\n17 | Gin tonic | 6.50 EUR | House cocktails | on sale | on the POS");
    ptfx_category_done(1, 1, 0);
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()),
                           core_str_from_cstr("\n5 | House cocktails | 2 on sale, 0 retired | defaults: tax group 2, "
                                              "unit 1 | order 3 | no stand | on the POS\n")) != CORE_NPOS);
}

static void t_a_re_order_and_a_rename_merge_into_one_change(ctest_t *t) {
    static const char merged[] = "Requested; not yet on the POS.\n5 | Коктейли | 2 on sale, 0 retired | defaults: tax "
                                 "group 2, unit 1 | order 8 | no stand | change waiting";
    open_listed_menu(t);
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"order\":8}",
           "Requested; not yet on the POS.\n5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | "
           "order 8 | no stand | change waiting");
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"name\":\"Коктейли\"}", merged);
    ptfx_category_done(1, 1, 0);
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"Коктейли\",\"order\":8}",
           "Unchanged; the category already reads so.\n5 | Коктейли | 2 on sale, 0 retired | defaults: tax group 2, "
           "unit 1 | order 8 | no stand | change waiting");
    ptfx_category_done(1, 2, 0);
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"name\":\"Коктейли\",\"order\":8}",
           "Unchanged; the category already reads so.\n5 | Коктейли | 2 on sale, 0 retired | defaults: tax group 2, "
           "unit 1 | order 8 | no stand | on the POS");
}

static void t_an_update_on_a_waiting_add_merges_into_it(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"new-1\",\"name\":\"Лято\"}",
           "Requested; not yet on the POS.\nnew-1 | Лято | 0 on sale, 0 retired | no defaults | order 12 | no stand | "
           "change waiting | empty");
}

static void t_a_failed_change_shows_its_reason_and_is_retried(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_UPDATE_CATEGORY, "{\"category\":\"7\",\"order\":6}"));
    ptfx_category_refused(1, 1, "");
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()),
                           core_str_from_cstr("| order 4 | no stand | last change failed: no reason given\n")) !=
                 CORE_NPOS);
    expect(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"7\",\"order\":4}",
           "Requested; not yet on the POS.\n7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | "
           "order 4 | no stand | change waiting");
    ptfx_category_refused(1, 2, "Locked by the fake POS");
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()),
                           core_str_from_cstr("\n7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 "
                                              "| order 4 | no stand | last change failed: Locked by the fake "
                                              "POS\n")) != CORE_NPOS);
}

static void list_long_category(uint32_t index, uint32_t first) {
    pos_put_category_t put = ptfx_category_of(first + index, index == 0 ? 0 : first + index - 1, INT32_MIN);
    char name[64] = "00 long category name that the POS keeps longer than here";
    name[0] = (char)('0' + index / 10);
    name[1] = (char)('0' + index % 10);
    put.stand = INT32_MAX;
    put.flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT;
    memset(put.stand_name, 'S', sizeof put.stand_name);
    ptfx_category_name(first + index, name);
    ptfx_put_category(&put);
}

static void t_sixty_four_long_category_lines_fit_the_budget(ctest_t *t) {
    static const uint32_t first = 2000000000u;
    static const char head[] = "64 categories.\n2000000000 | 00 long category name that the POS keeps longer than her "
                               "| 0 on sale, 0 retired | no defaults | order -2147483648 | stand SSSS";
    uint32_t index;
    CHECK(t, ptfx_open());
    for (index = 0; index < POS_GROUPS_CAP; index++) list_long_category(index, first);
    CHECK_EQ_U64(t, ptfx_failures(), 0);
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, !ptfx_error());
    CHECK(t, strncmp(ptfx_text(), head, sizeof head - 1) == 0);
    CHECK(t, strlen(ptfx_text()) <= POSTOOL_TEXT_BUDGET);
    CHECK(t, core_str_find(core_str_from_cstr(ptfx_text()), core_str_from_cstr("S | on the POS | empty | name "
                                                                               "shortened\n2000000001 | 01 ")) !=
                 CORE_NPOS);
}

CTEST_SUITE("postool_category",
            {"the_group_list_fills_order_stand_and_sync", t_the_group_list_fills_order_stand_and_sync},
            {"a_listed_category_without_products_is_marked_empty", t_a_listed_category_without_products_is_marked_empty},
            {"deleted_products_are_counted_and_gone_ones_are_not",
             t_deleted_products_are_counted_and_gone_ones_are_not},
            {"categories_gone_from_the_pos_are_not_listed", t_categories_gone_from_the_pos_are_not_listed},
            {"an_add_is_requested_and_numbered_new", t_an_add_is_requested_and_numbered_new},
            {"an_add_on_an_empty_mirror_is_listed", t_an_add_on_an_empty_mirror_is_listed},
            {"an_applied_add_takes_the_pos_id_and_keeps_new_working",
             t_an_applied_add_takes_the_pos_id_and_keeps_new_working},
            {"a_product_can_be_added_into_a_waiting_category", t_a_product_can_be_added_into_a_waiting_category},
            {"a_product_can_be_moved_into_a_waiting_category", t_a_product_can_be_moved_into_a_waiting_category},
            {"a_product_waiting_for_a_refused_category_says_why", t_a_product_waiting_for_a_refused_category_says_why},
            {"only_category_changes_have_their_own_first_line", t_only_category_changes_have_their_own_first_line},
            {"a_rename_waits_and_shows_on_product_lines", t_a_rename_waits_and_shows_on_product_lines},
            {"a_re_order_and_a_rename_merge_into_one_change", t_a_re_order_and_a_rename_merge_into_one_change},
            {"an_update_on_a_waiting_add_merges_into_it", t_an_update_on_a_waiting_add_merges_into_it},
            {"a_failed_change_shows_its_reason_and_is_retried", t_a_failed_change_shows_its_reason_and_is_retried},
            {"sixty_four_long_category_lines_fit_the_budget", t_sixty_four_long_category_lines_fit_the_budget})
