#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static const char gin[] = "17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS";
static const char mojito[] = "18 | Mojito | 7.00 EUR | Cocktails | on sale | on the POS";
static const char cappuccino[] = "23 | Cappuccino | 2.80 EUR | Hot drinks | on sale | on the POS";
static const char espresso[] = "22 | Espresso | 2.00 EUR | Hot drinks | on sale | on the POS";
static const char lemonade[] = "30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS";
static const char ayran[] = "31 | Айрян | 2.50 EUR | Soft drinks | retired | on the POS";
static const char entry[] = "40 | Вход вечер | 10.00 EUR | Вход | on sale | on the POS";

static void t_the_menu_lists_on_sale_products_by_category_then_name(ctest_t *test) {
    const char *const lines[] = {"6 products.", gin, mojito, cappuccino, espresso, lemonade, entry};
    CHECK(test, vp_menu());
    CHECK(test, vp_lists("", 0, vp_joined(lines, 7)));
}

static void t_retired_products_are_listed_only_when_asked(ctest_t *test) {
    const char *const lines[] = {"7 products.", gin, mojito, cappuccino, espresso, ayran, lemonade, entry};
    const char *const soft[] = {"2 products.", ayran, lemonade};
    CHECK(test, vp_menu());
    CHECK(test, vp_lists_all("", 0, vp_joined(lines, 8)));
    CHECK(test, vp_lists_all("", VP_SOFT, vp_joined(soft, 3)));
    CHECK(test, vp_lists("", VP_SOFT, "1 product.\n30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS"));
}

static void t_deleted_and_gone_products_show_with_include_retired(ctest_t *test) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    CHECK(test, vp_menu());
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_put(&deleted, "Old punch") && vp_item(80, 350, VP_SPECIALS, "Summer punch") && vp_pull_complete(75, 1));
    CHECK(test, vp_lists("", VP_SPECIALS, "0 products."));
    CHECK(test, vp_lists_all("", VP_SPECIALS,
                          "2 products.\n70 | Old punch | 3.00 EUR | Specials | deleted on the POS | -\n"
                          "80 | Summer punch | 3.50 EUR | Specials | gone from the POS | -"));
}

static void t_search_folds_ascii_letters(ctest_t *test) {
    CHECK(test, vp_menu());
    CHECK(test, vp_lists("GIN", 0, "1 product.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
    CHECK(test, vp_lists("ToNiC", 0, "1 product.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
    CHECK(test, vp_lists("UCC", VP_HOT, "1 product.\n23 | Cappuccino | 2.80 EUR | Hot drinks | on sale | on the POS"));
}

static void t_search_folds_cyrillic_capitals(ctest_t *test) {
    CHECK(test, vp_menu() && vp_item(51, 900, VP_SPECIALS, "Ёлка пунш"));
    CHECK(test, vp_lists("ЛИМОН", 0, "1 product.\n30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_lists("вход", 0, "1 product.\n40 | Вход вечер | 10.00 EUR | Вход | on sale | on the POS"));
    CHECK(test, vp_lists("ёЛКА", 0, "1 product.\n51 | Ёлка пунш | 9.00 EUR | Specials | on sale | on the POS"));
}

static void t_search_compares_other_letters_exactly(ctest_t *test) {
    CHECK(test, vp_menu() && vp_item(52, 550, VP_SPECIALS, "Crème brûlée") && vp_item(53, 560, VP_SPECIALS, "Ωmega shot"));
    CHECK(test, vp_lists("CRÈME", 0, "0 products.") && vp_lists("BRÛLÉE", 0, "0 products."));
    CHECK(test, vp_lists("CRèME BRûLéE", 0, "1 product.\n52 | Crème brûlée | 5.50 EUR | Specials | on sale | on the POS"));
    CHECK(test, vp_lists("ωMEGA", 0, "0 products."));
    CHECK(test, vp_lists("ΩMEGA", 0, "1 product.\n53 | Ωmega shot | 5.60 EUR | Specials | on sale | on the POS"));
}

static void t_an_unread_menu_says_so_on_the_first_line(ctest_t *test) {
    CHECK(test, vp_reset());
    CHECK(test, vp_lists("", 0, "0 products. The POS menu has not been read yet."));
    CHECK(test, vp_group(VP_SOFT, "Soft drinks"));
    CHECK(test, vp_lists("", 0, "0 products. The POS menu has not been read yet."));
    CHECK(test, vp_item(30, 400, VP_SOFT, "Лимонада"));
    CHECK(test, vp_lists("tonic", 0, "0 products."));
}

static void t_odd_names_and_categories_are_written_plainly(ctest_t *test) {
    pos_put_item twice = vp_put_of(63, 100, VP_COCKTAILS);
    twice.groups[1] = VP_SOFT;
    twice.n_groups = 2;
    CHECK(test, vp_menu() && vp_group(77, "") && vp_item(60, 100, 77, "Mystery") && vp_item(61, 100, 0, "Loose"));
    CHECK(test, vp_put(&twice, "Tab\there"));
    CHECK(test, vp_lists("mystery", 0, "1 product.\n60 | Mystery | 1.00 EUR | group 77 | on sale | on the POS"));
    CHECK(test, vp_lists("loose", 0, "1 product.\n61 | Loose | 1.00 EUR | no category | on sale | on the POS"));
    CHECK(test, vp_lists("tab", 0, "1 product.\n63 | Tab here | 1.00 EUR | Cocktails, Soft drinks | on sale | on the POS"));
}

static void t_a_missing_name_and_a_long_name_are_written_plainly(ctest_t *test) {
    CHECK(test, vp_menu() && vp_item(62, 100, VP_SPECIALS, ""));
    CHECK(test, vp_item(64, 100, VP_SPECIALS, "A very long cocktail name that the POS keeps much longer than we do"));
    CHECK(test, vp_lists("", VP_SPECIALS,
                         "2 products.\n62 | (no name) | 1.00 EUR | Specials | on sale | on the POS\n"
                         "64 | A very long cocktail name that the POS keeps much longer | 1.00 EUR | Specials | on sale | "
                         "on the POS | name shortened"));
}

static void t_products_without_a_category_come_last(ctest_t *test) {
    CHECK(test, vp_reset() && vp_group(VP_SOFT, "Soft drinks") && vp_item(61, 100, 0, "Apple") && vp_item(30, 400, VP_SOFT, "Water"));
    CHECK(test, vp_lists("", 0,
                      "2 products.\n30 | Water | 4.00 EUR | Soft drinks | on sale | on the POS\n"
                      "61 | Apple | 1.00 EUR | no category | on sale | on the POS"));
}

static void t_an_offset_skips_products_of_the_list(ctest_t *test) {
    const char *const lines[] = {"6 products.", lemonade, entry};
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    CHECK(test, vp_menu());
    answered.offset = 4;
    CHECK(test, vp_says(&answered, "", vp_joined(lines, 3)));
    answered.offset = 6;
    CHECK(test, vp_says(&answered, "", "6 products."));
    answered.offset = 512;
    CHECK(test, vp_says(&answered, "", "6 products."));
}

static void t_a_negative_price_on_the_pos_is_shown_with_a_sign(ctest_t *test) {
    CHECK(test, vp_menu() && vp_item(60, -120, VP_SOFT, "Deposit back") && vp_item(61, -2147483647 - 1, VP_SOFT, "Lowest"));
    CHECK(test, vp_lists("deposit", 0, "1 product.\n60 | Deposit back | -1.20 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_lists("lowest", 0, "1 product.\n61 | Lowest | -21474836.48 EUR | Soft drinks | on sale | on the POS"));
}

static void t_a_price_is_shown_with_two_decimals(ctest_t *test) {
    CHECK(test, vp_menu() && vp_item(60, 50, VP_SOFT, "Cheap") && vp_item(61, 1205, VP_SOFT, "Dear") && vp_item(62, 0, VP_SOFT, "Free"));
    CHECK(test, vp_lists("cheap", 0, "1 product.\n60 | Cheap | 0.50 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_lists("dear", 0, "1 product.\n61 | Dear | 12.05 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_lists("free", 0, "1 product.\n62 | Free | 0.00 EUR | Soft drinks | on sale | on the POS"));
}

CTEST_SUITE("view_products_list",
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
            {"a_missing_name_and_a_long_name_are_written_plainly", t_a_missing_name_and_a_long_name_are_written_plainly},
            {"products_without_a_category_come_last", t_products_without_a_category_come_last},
            {"an_offset_skips_products_of_the_list", t_an_offset_skips_products_of_the_list},
            {"a_price_is_shown_with_two_decimals", t_a_price_is_shown_with_two_decimals},
            {"a_negative_price_on_the_pos_is_shown_with_a_sign", t_a_negative_price_on_the_pos_is_shown_with_a_sign})
