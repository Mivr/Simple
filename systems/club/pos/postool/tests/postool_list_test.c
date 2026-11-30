#include "ctest/ctest.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char gin[] = "17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS";
static const char mojito[] = "18 | Mojito | 7.00 EUR | Cocktails | on sale | on the POS";
static const char cappuccino[] = "23 | Cappuccino | 2.80 EUR | Hot drinks | on sale | on the POS";
static const char espresso[] = "22 | Espresso | 2.00 EUR | Hot drinks | on sale | on the POS";
static const char lemonade[] = "30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS";
static const char ayran[] = "31 | Айрян | 2.50 EUR | Soft drinks | retired | on the POS";
static const char entry[] = "40 | Вход вечер | 10.00 EUR | Вход | on sale | on the POS";

static void expect(ctest_t *t, unsigned tool, const char *args, const char *text) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, !ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
}

static void join(core_buf_t *text, const char *const *lines, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(text, '\n');
        core_buf_put_str(text, core_str_from_cstr(lines[index]));
    }
}

static char storage[2048];

static void expect_lines(ctest_t *t, unsigned tool, const char *args, const char *const *lines, size_t count) {
    core_buf_t text;
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    join(&text, lines, count);
    expect(t, tool, args, core_buf_cstr(&text));
}

static void open_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_the_menu_lists_on_sale_products_by_category_then_name(ctest_t *t) {
    const char *const lines[] = {"6 products.", gin, mojito, cappuccino, espresso, lemonade, entry};
    open_menu(t);
    expect_lines(t, PTFX_LIST_PRODUCTS, NULL, lines, 7);
    expect_lines(t, PTFX_LIST_PRODUCTS, "{}", lines, 7);
    expect_lines(t, PTFX_LIST_PRODUCTS, "{\"include_retired\":false}", lines, 7);
}

static void t_retired_products_are_listed_only_when_asked(ctest_t *t) {
    const char *const lines[] = {"7 products.", gin, mojito, cappuccino, espresso, ayran, lemonade, entry};
    const char *const soft[] = {"2 products.", ayran, lemonade};
    open_menu(t);
    expect_lines(t, PTFX_LIST_PRODUCTS, "{\"include_retired\":true}", lines, 8);
    expect_lines(t, PTFX_LIST_PRODUCTS, "{\"include_retired\":true,\"category\":\"Soft drinks\"}", soft, 3);
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"Soft drinks\"}", "1 product.\n30 | Лимонада | 4.00 EUR | "
                                                                    "Soft drinks | on sale | on the POS");
}

static void t_deleted_and_gone_products_show_with_include_retired(ctest_t *t) {
    pos_put_item_t deleted = ptfx_put_of(70, 300, PTFX_SPECIALS);
    open_menu(t);
    deleted.status = POS_STATUS_DELETED;
    ptfx_put(&deleted, "Old punch");
    ptfx_item(80, 350, PTFX_SPECIALS, "Summer punch");
    ptfx_pull_complete(75, 1);
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"Specials\"}", "0 products.");
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"Specials\",\"include_retired\":true}",
           "2 products.\n70 | Old punch | 3.00 EUR | Specials | deleted on the POS | -\n"
           "80 | Summer punch | 3.50 EUR | Specials | gone from the POS | -");
}

static void t_search_folds_ascii_letters(ctest_t *t) {
    open_menu(t);
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"GIN\"}", "1 product.\n17 | Gin tonic | 6.50 EUR | Cocktails | "
                                                          "on sale | on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"  ToNiC \"}", "1 product.\n17 | Gin tonic | 6.50 EUR | "
                                                               "Cocktails | on sale | on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"UCC\",\"category\":\"7\"}", "1 product.\n23 | Cappuccino | "
                                                                          "2.80 EUR | Hot drinks | on sale | on the POS");
}

static void t_search_folds_cyrillic_capitals(ctest_t *t) {
    open_menu(t);
    ptfx_item(51, 900, PTFX_SPECIALS, "Ёлка пунш");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"ЛИМОН\"}", "1 product.\n30 | Лимонада | 4.00 EUR | Soft drinks | "
                                                            "on sale | on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"вход\"}", "1 product.\n40 | Вход вечер | 10.00 EUR | Вход | on sale "
                                                           "| on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"ёЛКА\"}", "1 product.\n51 | Ёлка пунш | 9.00 EUR | Specials | "
                                                           "on sale | on the POS");
}

static void t_search_compares_other_letters_exactly(ctest_t *t) {
    open_menu(t);
    ptfx_item(52, 550, PTFX_SPECIALS, "Crème brûlée");
    ptfx_item(53, 560, PTFX_SPECIALS, "Ωmega shot");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"CRÈME\"}", "0 products.");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"BRÛLÉE\"}", "0 products.");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"CRèME BRûLéE\"}", "1 product.\n52 | Crème brûlée | 5.50 EUR | "
                                                                   "Specials | on sale | on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"ωMEGA\"}", "0 products.");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"ΩMEGA\"}", "1 product.\n53 | Ωmega shot | 5.60 EUR | Specials | "
                                                            "on sale | on the POS");
}

static void t_an_unread_menu_says_so_on_the_first_line(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect(t, PTFX_LIST_PRODUCTS, NULL, "0 products. The POS menu has not been read yet.");
    expect(t, PTFX_LIST_CATEGORIES, NULL, "0 categories. The POS menu has not been read yet.");
    ptfx_group(PTFX_SOFT, "Soft drinks");
    expect(t, PTFX_LIST_PRODUCTS, NULL, "0 products. The POS menu has not been read yet.");
    ptfx_item(30, 400, PTFX_SOFT, "Лимонада");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"tonic\"}", "0 products.");
}

static void t_odd_names_and_categories_are_written_plainly(ctest_t *t) {
    pos_put_item_t twice = ptfx_put_of(63, 100, PTFX_COCKTAILS);
    open_menu(t);
    twice.groups[1] = PTFX_SOFT;
    twice.n_groups = 2;
    ptfx_group(77, "");
    ptfx_item(60, 100, 77, "Mystery");
    ptfx_item(61, 100, 0, "Loose");
    ptfx_item(62, 100, PTFX_SPECIALS, "");
    ptfx_put(&twice, "Tab\there");
    ptfx_item(64, 100, PTFX_SPECIALS, "A very long cocktail name that the POS keeps much longer than we do");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"mystery\"}", "1 product.\n60 | Mystery | 1.00 EUR | group 77 | "
                                                              "on sale | on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"loose\"}", "1 product.\n61 | Loose | 1.00 EUR | no category | "
                                                            "on sale | on the POS");
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"Specials\"}",
           "2 products.\n62 | (no name) | 1.00 EUR | Specials | on sale | on the POS\n"
           "64 | A very long cocktail name that the POS keeps much longer | 1.00 EUR | Specials | on sale | "
           "on the POS | name shortened");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"tab\"}", "1 product.\n63 | Tab here | 1.00 EUR | Cocktails, "
                                                          "Soft drinks | on sale | on the POS");
}

static void t_products_without_a_category_come_last(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_group(PTFX_SOFT, "Soft drinks");
    ptfx_item(61, 100, 0, "Apple");
    ptfx_item(30, 400, PTFX_SOFT, "Water");
    expect(t, PTFX_LIST_PRODUCTS, NULL, "2 products.\n30 | Water | 4.00 EUR | Soft drinks | on sale | on the POS\n"
                                        "61 | Apple | 1.00 EUR | no category | on sale | on the POS");
}

static void t_categories_list_counts_and_defaults(ctest_t *t) {
    const char *const lines[] = {
        "5 categories.",
        "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -",
        "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -",
        "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order - | stand - | -",
        "15 | Specials | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty",
        "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -"};
    open_menu(t);
    expect_lines(t, PTFX_LIST_CATEGORIES, NULL, lines, 6);
    expect_lines(t, PTFX_LIST_CATEGORIES, "{}", lines, 6);
}

static void t_category_defaults_come_from_the_newest_product_on_sale(ctest_t *t) {
    pos_put_item_t newest = ptfx_put_of(29, 300, PTFX_HOT);
    pos_put_item_t forbidden = ptfx_put_of(90, 300, PTFX_HOT);
    open_menu(t);
    newest.tax_group = 3;
    newest.unit = 4;
    forbidden.tax_group = 8;
    forbidden.forbid = 1;
    ptfx_put(&newest, "Latte");
    ptfx_put(&forbidden, "Old latte");
    expect(t, PTFX_LIST_CATEGORIES, NULL,
           "5 categories.\n"
           "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -\n"
           "7 | Hot drinks | 3 on sale, 1 retired | defaults: tax group 3, unit 4 | order - | stand - | -\n"
           "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order - | stand - | -\n"
           "15 | Specials | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty\n"
           "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -");
}

static void t_one_category_and_a_shortened_name(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_group(33, "Long drinks served in the tall glasses at the back bar ok");
    ptfx_group(34, "");
    expect(t, PTFX_LIST_CATEGORIES, NULL,
           "2 categories.\n34 | (no name) | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty\n"
           "33 | Long drinks served in the tall glasses at the back bar o | 0 on sale, 0 retired | no defaults | "
           "order - | stand - | - | empty | name shortened");
    CHECK(t, ptfx_open());
    ptfx_group(33, "Beer");
    expect(t, PTFX_LIST_CATEGORIES, NULL,
           "1 category.\n33 | Beer | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty");
}

static void t_an_offset_skips_products_of_the_list(ctest_t *t) {
    const char *const lines[] = {"6 products.", lemonade, entry};
    open_menu(t);
    expect_lines(t, PTFX_LIST_PRODUCTS, "{\"offset\":4}", lines, 3);
    expect(t, PTFX_LIST_PRODUCTS, "{\"offset\":6}", "6 products.");
    expect(t, PTFX_LIST_PRODUCTS, "{\"offset\":512}", "6 products.");
}

CTEST_SUITE("postool_list",
            {"the_menu_lists_on_sale_products_by_category_then_name",
             t_the_menu_lists_on_sale_products_by_category_then_name},
            {"retired_products_are_listed_only_when_asked", t_retired_products_are_listed_only_when_asked},
            {"deleted_and_gone_products_show_with_include_retired",
             t_deleted_and_gone_products_show_with_include_retired},
            {"search_folds_ascii_letters", t_search_folds_ascii_letters},
            {"search_folds_cyrillic_capitals", t_search_folds_cyrillic_capitals},
            {"search_compares_other_letters_exactly", t_search_compares_other_letters_exactly},
            {"an_unread_menu_says_so_on_the_first_line", t_an_unread_menu_says_so_on_the_first_line},
            {"odd_names_and_categories_are_written_plainly", t_odd_names_and_categories_are_written_plainly},
            {"products_without_a_category_come_last", t_products_without_a_category_come_last},
            {"categories_list_counts_and_defaults", t_categories_list_counts_and_defaults},
            {"category_defaults_come_from_the_newest_product_on_sale",
             t_category_defaults_come_from_the_newest_product_on_sale},
            {"one_category_and_a_shortened_name", t_one_category_and_a_shortened_name},
            {"an_offset_skips_products_of_the_list", t_an_offset_skips_products_of_the_list})
