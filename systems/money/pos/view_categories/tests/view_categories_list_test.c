#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

enum { LONG_FIRST = 2000000000 };

static const char cocktails[] =
    "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS";
static const char hot[] =
    "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS";
static const char soft[] =
    "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS";
static const char specials[] =
    "15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | empty";
static const char door[] =
    "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS";

static void t_the_group_list_fills_order_stand_and_sync(ctest_t *test) {
    const char *const lines[] = {"5 categories.", cocktails, hot, soft, specials, door};
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_lists_categories(vc_joined(lines, 6)));
}

static void t_a_listed_category_without_products_is_marked_empty(ctest_t *test) {
    const char *const lines[] = {
        "6 categories.", cocktails, hot,
        "20 | Snacks | 0 on sale, 0 retired | no defaults | order 0 | no stand | on the POS | empty", soft, specials, door};
    CHECK(test, vc_listed_menu() && vc_group(20, "Snacks") && vc_category_listed(20, 0));
    CHECK(test, vc_lists_categories(vc_joined(lines, 7)));
}

static void t_deleted_products_are_counted_and_gone_ones_are_not(ctest_t *test) {
    pos_put_item deleted = vc_put_of(70, 300, VC_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vc_listed_menu() && vc_put(&deleted, "Old punch") && vc_item(80, 350, VC_SPECIALS, "Summer punch"));
    CHECK(test, vc_pull_complete(75, 1));
    CHECK(test, vc_lists_categories("5 categories.\n"
                            "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS\n"
                            "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS\n"
                            "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS\n"
                            "15 | Specials | 0 on sale, 0 retired, 1 deleted on the POS | no defaults | order 9 | no stand | on the POS\n"
                            "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS"));
}

static void t_categories_gone_from_the_pos_are_not_listed(ctest_t *test) {
    const char *const lines[] = {"3 categories.", cocktails, hot, soft};
    pos_group_id gone = {.group = VC_SPECIALS};
    pos_group_id also = {.group = VC_DOOR};
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_fold(POS_CATEGORY_GONE, &gone, sizeof gone) && vc_fold(POS_CATEGORY_GONE, &also, sizeof also));
    CHECK(test, vc_lists_categories(vc_joined(lines, 4)));
}

static void t_an_unread_menu_says_so_on_the_first_line(ctest_t *test) {
    CHECK(test, vc_reset());
    CHECK(test, vc_lists_categories("0 categories. The POS menu has not been read yet."));
    CHECK(test, vc_group(VC_SOFT, "Soft drinks") && vc_item(30, 400, VC_SOFT, "Лимонада"));
    CHECK(test, vc_lists_categories("1 category.\n9 | Soft drinks | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | "
                                    "order - | stand - | -"));
}

static void t_categories_list_counts_and_defaults(ctest_t *test) {
    const char *const lines[] = {
        "5 categories.",
        "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -",
        "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -",
        "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order - | stand - | -",
        "15 | Specials | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty",
        "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -"};
    CHECK(test, vc_menu());
    CHECK(test, vc_lists_categories(vc_joined(lines, 6)));
}

static void t_category_defaults_come_from_the_newest_product_on_sale(ctest_t *test) {
    pos_put_item newest = vc_put_of(29, 300, VC_HOT);
    pos_put_item forbidden = vc_put_of(90, 300, VC_HOT);
    newest.tax_group = 3;
    newest.unit = 4;
    forbidden.tax_group = 8;
    forbidden.forbid = 1;
    CHECK(test, vc_menu() && vc_put(&newest, "Latte") && vc_put(&forbidden, "Old latte"));
    CHECK(test, vc_lists_categories(
                    "5 categories.\n"
                    "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -\n"
                    "7 | Hot drinks | 3 on sale, 1 retired | defaults: tax group 3, unit 4 | order - | stand - | -\n"
                    "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order - | stand - | -\n"
                    "15 | Specials | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty\n"
                    "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order - | stand - | -"));
}

static void t_one_category_and_a_shortened_name(ctest_t *test) {
    CHECK(test, vc_reset() && vc_group(33, "Long drinks served in the tall glasses at the back bar ok") && vc_group(34, ""));
    CHECK(test, vc_lists_categories(
                    "2 categories.\n34 | (no name) | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty\n"
                    "33 | Long drinks served in the tall glasses at the back bar o | 0 on sale, 0 retired | no defaults | "
                    "order - | stand - | - | empty | name shortened"));
    CHECK(test, vc_reset() && vc_group(33, "Beer"));
    CHECK(test, vc_lists_categories("1 category.\n33 | Beer | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty"));
}

static bool list_long_category(uint32_t index) {
    pos_category_set set = {.group = LONG_FIRST + index, .order = INT32_MIN, .stand = INT32_MAX,
                            .flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT};
    char name[64] = "00 long category name that the POS keeps longer than here";
    name[0] = (char)('0' + index / 10u);
    name[1] = (char)('0' + index % 10u);
    memset(set.stand_name, 'S', sizeof set.stand_name);
    return vc_group(set.group, name) && vc_fold(POS_CATEGORY_SET, &set, sizeof set);
}

static void t_sixty_four_long_category_lines_fit_the_budget(ctest_t *test) {
    static const char head[] = "64 categories.\n2000000000 | 00 long category name that the POS keeps longer than her "
                               "| 0 on sale, 0 retired | no defaults | order -2147483648 | stand SSSS";
    core_str_t text = {"", 0};
    bool is_error = true;
    CHECK(test, vc_reset());
    for (uint32_t index = 0; index < POS_GROUPS_CAP; index++) CHECK(test, list_long_category(index));
    CHECK(test, vc_listed_text(&text, &is_error) && !is_error);
    CHECK(test, strncmp(text.ptr, head, sizeof head - 1) == 0);
    CHECK(test, text.len <= VIEW_CATEGORIES_TEXT_BUDGET);
    CHECK(test, strstr(text.ptr, "S | on the POS | empty | name shortened\n2000000001 | 01 ") != NULL);
}

CTEST_SUITE("view_categories_list",
            {"the_group_list_fills_order_stand_and_sync", t_the_group_list_fills_order_stand_and_sync},
            {"a_listed_category_without_products_is_marked_empty", t_a_listed_category_without_products_is_marked_empty},
            {"deleted_products_are_counted_and_gone_ones_are_not", t_deleted_products_are_counted_and_gone_ones_are_not},
            {"categories_gone_from_the_pos_are_not_listed", t_categories_gone_from_the_pos_are_not_listed},
            {"an_unread_menu_says_so_on_the_first_line", t_an_unread_menu_says_so_on_the_first_line},
            {"categories_list_counts_and_defaults", t_categories_list_counts_and_defaults},
            {"category_defaults_come_from_the_newest_product_on_sale",
             t_category_defaults_come_from_the_newest_product_on_sale},
            {"one_category_and_a_shortened_name", t_one_category_and_a_shortened_name},
            {"sixty_four_long_category_lines_fit_the_budget", t_sixty_four_long_category_lines_fit_the_budget})
