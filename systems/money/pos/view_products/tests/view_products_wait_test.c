#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static bool summer_category(void) {
    return vp_local_category(1, 1, "Лятно меню");
}

static bool water_into_summer(void) {
    vp_change_spec spec = {.change = 2, .rev = 1, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .price_cents = 300,
                           .group = POS_GROUP_LOCAL + 1u, .name = "Ледена вода"};
    return vp_change(&spec);
}

static void t_a_product_can_be_added_into_a_waiting_category(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_ADD_PRODUCT, POS_OUTCOME_CHANGED);
    CHECK(test, vp_menu() && summer_category() && water_into_summer());
    answered.key = 8;
    CHECK(test, vp_says(&answered, "", "Requested; not yet on the POS.\n"
                                       "new-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting"));
    CHECK(test, vp_changes_say(8, "new-8: change waiting until category new-1 is on the POS.\nRequested: add with name \"Ледена вода\", "
                               "category Лятно меню, price 3.00 EUR, tax group 2, unit 1, inventory number CLUB-8.\n"
                               "new-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting"));
    CHECK(test, vp_lists("", POS_GROUP_LOCAL + 1u, "1 product.\nnew-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting"));
}

static void t_the_list_counts_the_category_changes_too(ctest_t *test) {
    CHECK(test, vp_menu() && summer_category() && water_into_summer());
    CHECK(test, vp_changes_say(0, "1 change: 1 waiting, 0 failed.\nCategory changes: 1 waiting, 0 failed; list_categories shows them.\n"
                               "new-8 | waiting | add with name \"Ледена вода\", category Лятно меню, price 3.00 EUR, tax group 2, unit 1, "
                               "inventory number CLUB-8"));
}

static void t_a_product_can_be_moved_into_a_waiting_category(ctest_t *test) {
    vp_change_spec spec = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
    CHECK(test, vp_menu() && summer_category());
    spec.key = vp_key_of(17);
    CHECK(test, vp_change(&spec));
    CHECK(test, vp_changes_say(spec.key, "17: change waiting until category new-1 is on the POS.\nRequested: category Лятно меню.\n"
                                      "17 | Gin tonic | 6.50 EUR | Лятно меню | on sale | change waiting"));
}

static void t_a_product_waiting_for_a_refused_category_says_why(ctest_t *test) {
    CHECK(test, vp_menu() && summer_category() && water_into_summer() && vp_category_failed(1, "Group name refused"));
    CHECK(test, vp_changes_say(8, "new-8: change waiting; category new-1 was not added to the POS: Group name refused\nRequested: add with "
                               "name \"Ледена вода\", category Лятно меню, price 3.00 EUR, tax group 2, unit 1, inventory number CLUB-8.\n"
                               "new-8 | Ледена вода | 3.00 EUR | Лятно меню | on sale | change waiting"));
    CHECK(test, vp_changes_say(0, "1 change: 1 waiting, 0 failed.\nCategory changes: 0 waiting, 1 failed; list_categories shows them.\n"
                               "new-8 | waiting | add with name \"Ледена вода\", category Лятно меню, price 3.00 EUR, tax group 2, unit 1, "
                               "inventory number CLUB-8"));
}

static void t_only_category_changes_have_their_own_first_line(ctest_t *test) {
    CHECK(test, vp_menu());
    CHECK(test, vp_changes_say(0, "0 changes: nothing is waiting for the POS."));
    CHECK(test, summer_category());
    CHECK(test, vp_changes_say(0, "0 changes: no product change is waiting for the POS.\n"
                               "Category changes: 1 waiting, 0 failed; list_categories shows them."));
}

static void t_only_a_failed_category_change_is_told_on_its_own(ctest_t *test) {
    CHECK(test, vp_menu() && summer_category() && vp_category_failed(1, "Group name refused"));
    CHECK(test, vp_changes_say(0, "0 changes: no product change is waiting for the POS.\n"
                                  "Category changes: 0 waiting, 1 failed; list_categories shows them."));
}

static void t_a_rename_waits_and_shows_on_product_lines(ctest_t *test) {
    pos_category_change_set rename = {.change = 1, .rev = 1, .group = VP_COCKTAILS, .kind = POS_CHANGE_UPDATE,
                                      .mask = POS_CATEGORY_FIELD_NAME};
    CHECK(test, vp_menu());
    vp_copy(rename.name, sizeof rename.name, "House cocktails");
    CHECK(test, vp_fold(POS_CATEGORY_CHANGE_SET, &rename, sizeof rename));
    CHECK(test, vp_lists("gin", 0, "1 product.\n17 | Gin tonic | 6.50 EUR | House cocktails | on sale | on the POS"));
}

CTEST_SUITE("view_products_wait",
            {"a_product_can_be_added_into_a_waiting_category", t_a_product_can_be_added_into_a_waiting_category},
            {"the_list_counts_the_category_changes_too", t_the_list_counts_the_category_changes_too},
            {"a_product_can_be_moved_into_a_waiting_category", t_a_product_can_be_moved_into_a_waiting_category},
            {"a_product_waiting_for_a_refused_category_says_why", t_a_product_waiting_for_a_refused_category_says_why},
            {"only_category_changes_have_their_own_first_line", t_only_category_changes_have_their_own_first_line},
            {"only_a_failed_category_change_is_told_on_its_own", t_only_a_failed_category_change_is_told_on_its_own},
            {"a_rename_waits_and_shows_on_product_lines", t_a_rename_waits_and_shows_on_product_lines})
