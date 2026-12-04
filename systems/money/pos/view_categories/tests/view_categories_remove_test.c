#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

enum { MANY_DRINKS = 400, FIRST_DRINK = 1000 };

static pos_answered_categories removal(uint8_t outcome, uint8_t reason, uint32_t group) {
    pos_answered_categories answered = vc_answered(POS_TOOL_REMOVE_CATEGORY, outcome);
    answered.reason = reason;
    answered.group = group;
    return answered;
}

static bool refused_with(const pos_answered_categories *answered, const char *expected) {
    return vc_says_error(answered, "", expected);
}

static bool add_summer(void) {
    vc_category_spec spec = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + 1u, .order = 12, .kind = POS_CHANGE_ADD,
                             .mask = POS_CATEGORY_FIELDS_ALL, .name = "Лятно меню"};
    return vc_category_update(&spec);
}

static bool water_into_summer(uint32_t change) {
    vc_change_spec product = {.change = change, .rev = 1, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL,
                              .price_cents = 300, .group = POS_GROUP_LOCAL + 1u, .name = "Ледена вода"};
    return vc_change(&product);
}

static void t_a_category_with_products_lists_them(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_HOLDING, VC_COCKTAILS);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&answered, "Refused: the POS does not let this server delete categories; category 5 (Cocktails) still "
                                        "holds 2 products. Move them to another category with update_product, then a person can delete it "
                                        "in the POS back office (Стоки, Артикулни групи).\n5 | Cocktails | 2 on sale, 0 retired | "
                                        "defaults: tax group 2, unit 1 | order 3 | no stand | on the POS\n17 | Gin tonic | 6.50 EUR | "
                                        "Cocktails | on sale | on the POS\n18 | Mojito | 7.00 EUR | Cocktails | on sale | on the POS"));
}

static void t_retired_and_deleted_products_are_listed_but_not_gone_ones(ctest_t *test) {
    pos_answered_categories soft = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_HOLDING, VC_SOFT);
    pos_answered_categories specials = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_HOLDING, VC_SPECIALS);
    pos_put_item deleted = vc_put_of(70, 300, VC_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&soft, "Refused: the POS does not let this server delete categories; category 9 (Soft drinks) still "
                                    "holds 2 products. Move them to another category with update_product, then a person can delete it "
                                    "in the POS back office (Стоки, Артикулни групи).\n9 | Soft drinks | 1 on sale, 1 retired | "
                                    "defaults: tax group 2, unit 1 | order 5 | no stand | on the POS\n31 | Айрян | 2.50 EUR | Soft "
                                    "drinks | retired | on the POS\n30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vc_put(&deleted, "Old punch") && vc_item(80, 350, VC_SPECIALS, "Summer punch") && vc_pull_complete(75, 1));
    CHECK(test, refused_with(&specials, "Refused: the POS does not let this server delete categories; category 15 (Specials) still "
                                        "holds 1 product. Move them to another category with update_product, then a person can delete it "
                                        "in the POS back office (Стоки, Артикулни групи)."
                                        "\n15 | Specials | 0 on sale, 0 retired, 1 deleted on the POS | "
                                        "no defaults | order 9 | no stand | on the POS\n70 | Old punch | 3.00 EUR | Specials | deleted on the "
                                        "POS | -"));
}

static void t_an_empty_category_says_where_to_delete_it(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_EMPTY, VC_SPECIALS);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&answered, "Refused: the POS does not let this server delete categories; category 15 (Specials) holds "
                                        "no products, so a person can delete it in the POS back office (Стоки, Артикулни групи).\n"
                                        "15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | empty"));
}

static void t_a_waiting_add_is_not_removable(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_WAITING_ADD, POS_GROUP_LOCAL + 1u);
    CHECK(test, vc_listed_menu() && add_summer());
    CHECK(test, refused_with(&answered, "Refused: category new-1 (Лятно меню) is still waiting to be added to the POS and cannot be "
                                        "withdrawn now; once it is on the POS, a person can delete it in the POS back office (Стоки, "
                                        "Артикулни групи).\nnew-1 | Лятно меню | 0 on sale, 0 retired | no defaults | order 12 | no "
                                        "stand | change waiting | empty"));
}

static void t_a_gone_category_is_not_removable(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_GONE, VC_SPECIALS);
    pos_group_id gone = {.group = VC_SPECIALS};
    CHECK(test, vc_listed_menu() && vc_fold(POS_CATEGORY_GONE, &gone, sizeof gone));
    CHECK(test, refused_with(&answered, "Refused: category 15 is gone from the POS."));
}

static void t_a_refused_add_is_discarded_without_a_line(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_DROPPED, 0, POS_GROUP_LOCAL + 1u);
    CHECK(test, vc_listed_menu() && add_summer() && vc_category_failed(1, "Group name refused"));
    CHECK(test, vc_says(&answered, "", "Removed; the POS had refused to add it, so it never reached the POS."));
}

static void t_products_waiting_for_a_refused_add_are_listed(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_REFUSED, POS_REJECT_CATEGORY_IN_USE, POS_GROUP_LOCAL + 1u);
    CHECK(test, vc_listed_menu() && add_summer() && water_into_summer(2) && vc_category_failed(1, "Group name refused"));
    CHECK(test, refused_with(&answered, "Refused: 1 product waits to go into category new-1 (Лятно меню); give them another category "
                                        "with update_product, or remove them with remove_product, first.\nnew-8 | Ледена вода | 3.00 EUR | "
                                        "Лятно меню | on sale | change waiting"));
}

static void t_an_unknown_category_in_use_is_named_by_its_number(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_REFUSED, POS_REJECT_CATEGORY_IN_USE, 999);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&answered, "Refused: 0 products wait to go into category 999; give them another category with "
                                        "update_product, or remove them with remove_product, first."));
}

static void add_many_drinks(void) {
    for (unsigned index = 0; index < MANY_DRINKS; index++) {
        char name[16] = "Drink 000";
        name[6] = (char)('0' + index / 100u);
        name[7] = (char)('0' + index / 10u % 10u);
        name[8] = (char)('0' + index % 10u);
        (void)vc_item(FIRST_DRINK + index, 700, VC_COCKTAILS, name);
    }
}

static size_t lines_of(const char *text) {
    size_t count = 1;
    for (; *text != '\0'; text++) count += *text == '\n' ? 1u : 0u;
    return count;
}

static bool ends_with(const char *text, const char *tail) {
    size_t length = strlen(text);
    return length > strlen(tail) && strcmp(text + length - strlen(tail), tail) == 0;
}

static bool cut_list_is_whole_lines(core_str_t text) {
    static const char tail[] = " more not shown; list_products with category 5 and include_retired shows them.";
    static const char head[] = "Refused: the POS does not let this server delete categories; category 5 (Cocktails) still holds 402 products.";
    const char *last = strrchr(text.ptr, '\n');
    size_t shown = lines_of(text.ptr) - 3u;
    if (text.len > VIEW_CATEGORIES_TEXT_BUDGET || strncmp(text.ptr, head, sizeof head - 1u) != 0) return false;
    if (last == NULL || !ends_with(last, tail)) return false;
    return shown > 0u && shown < MANY_DRINKS + 2u && strtoul(last + 1, NULL, 10) == MANY_DRINKS + 2u - shown;
}

static void t_a_long_product_list_is_cut_at_the_budget(ctest_t *test) {
    pos_answered_categories answered = removal(POS_OUTCOME_NOT_REMOVABLE, POS_REMOVE_HOLDING, VC_COCKTAILS);
    core_str_t text = {"", 0};
    bool is_error = false;
    CHECK(test, vc_menu());
    add_many_drinks();
    CHECK(test, vc_deliver(&answered, NULL, 0) == EVTEST_OK);
    CHECK(test, vc_rendered(&text, &is_error) && is_error);
    CHECK(test, cut_list_is_whole_lines(text));
}

CTEST_SUITE("view_categories_remove",
            {"a_category_with_products_lists_them", t_a_category_with_products_lists_them},
            {"retired_and_deleted_products_are_listed_but_not_gone_ones", t_retired_and_deleted_products_are_listed_but_not_gone_ones},
            {"an_empty_category_says_where_to_delete_it", t_an_empty_category_says_where_to_delete_it},
            {"a_waiting_add_is_not_removable", t_a_waiting_add_is_not_removable},
            {"a_gone_category_is_not_removable", t_a_gone_category_is_not_removable},
            {"a_refused_add_is_discarded_without_a_line", t_a_refused_add_is_discarded_without_a_line},
            {"products_waiting_for_a_refused_add_are_listed", t_products_waiting_for_a_refused_add_are_listed},
            {"an_unknown_category_in_use_is_named_by_its_number", t_an_unknown_category_in_use_is_named_by_its_number},
            {"a_long_product_list_is_cut_at_the_budget", t_a_long_product_list_is_cut_at_the_budget})
