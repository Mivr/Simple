#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

static const char summer_waiting[] =
    "new-1 | Лятно меню | 0 on sale, 0 retired | no defaults | order 12 | no stand | change waiting | empty";

static bool add_summer(const char *name) {
    vc_category_spec spec = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + VC_LOCAL_FIRST, .order = 12, .kind = POS_CHANGE_ADD,
                             .mask = POS_CATEGORY_FIELDS_ALL, .name = name};
    return vc_category_update(&spec);
}

static bool rename_cocktails(uint32_t change, uint32_t rev, uint8_t mask, uint16_t order) {
    vc_category_spec spec = {.change = change, .rev = rev, .group = VC_COCKTAILS, .order = order, .kind = POS_CHANGE_UPDATE,
                             .mask = mask, .name = "Коктейли"};
    return vc_category_update(&spec);
}

static pos_answered_categories category_answer(uint16_t tool, uint8_t outcome, uint32_t group) {
    pos_answered_categories answered = vc_answered(tool, outcome);
    answered.group = group;
    return answered;
}

static void t_an_add_is_requested_and_numbered_new(ctest_t *test) {
    pos_answered_categories added = category_answer(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_CHANGED, POS_GROUP_LOCAL + 1u);
    const char *const lines[] = {"Requested; not yet on the POS.", summer_waiting};
    CHECK(test, vc_listed_menu() && add_summer("Лятно меню"));
    CHECK(test, vc_says(&added, "", vc_joined(lines, 2)));
    CHECK(test, vc_lists_categories("6 categories.\n"
                                    "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS\n"
                                    "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS\n"
                                    "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS\n"
                                    "15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | empty\n"
                                    "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS\n"
                                    "new-1 | Лятно меню | 0 on sale, 0 retired | no defaults | order 12 | no stand | change waiting | empty"));
}

static void t_an_add_on_an_empty_mirror_is_listed(ctest_t *test) {
    pos_answered_categories added = category_answer(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_CHANGED, POS_GROUP_LOCAL + 1u);
    vc_category_spec spec = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + 1u, .kind = POS_CHANGE_ADD,
                             .mask = POS_CATEGORY_FIELD_NAME, .name = "Specials"};
    CHECK(test, vc_reset() && vc_category_update(&spec));
    CHECK(test, vc_says(&added, "", "Requested; not yet on the POS.\nnew-1 | Specials | 0 on sale, 0 retired | no defaults | "
                                    "order 0 | no stand | change waiting | empty"));
    CHECK(test, vc_lists_categories("1 category.\nnew-1 | Specials | 0 on sale, 0 retired | no defaults | order 0 | no stand | "
                                    "change waiting | empty"));
}

static void t_an_applied_add_takes_the_pos_id_and_keeps_new_working(ctest_t *test) {
    pos_answered_categories again = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_UNCHANGED, 31);
    vc_change_spec product = {.change = 2, .rev = 1, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .price_cents = 300,
                              .group = POS_GROUP_LOCAL + 1u, .name = "Ледена вода"};
    CHECK(test, vc_listed_menu() && add_summer("Лятно меню") && vc_change(&product));
    CHECK(test, vc_category_applied(1, 1, 31));
    CHECK(test, vc_lists_categories("6 categories.\n"
                                    "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS\n"
                                    "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS\n"
                                    "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS\n"
                                    "15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | empty\n"
                                    "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS\n"
                                    "31 | Лятно меню | 1 on sale, 0 retired | no defaults | order - | stand - | -"));
    CHECK(test, vc_says(&again, "", "Unchanged; the category already reads so.\n"
                                    "31 | Лятно меню | 1 on sale, 0 retired | no defaults | order - | stand - | -"));
}

static void t_a_rename_waits_and_shows_on_the_line(ctest_t *test) {
    pos_answered_categories renamed = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_CHANGED, VC_COCKTAILS);
    CHECK(test, vc_listed_menu() && rename_cocktails(1, 1, POS_CATEGORY_FIELD_NAME, 0));
    CHECK(test, vc_says(&renamed, "", "Requested; not yet on the POS.\n5 | Коктейли | 2 on sale, 0 retired | defaults: tax group 2, "
                                      "unit 1 | order 3 | no stand | change waiting"));
}

static void t_a_re_order_and_a_rename_show_as_one_change(ctest_t *test) {
    pos_answered_categories renamed = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_CHANGED, VC_COCKTAILS);
    pos_answered_categories again = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_UNCHANGED, VC_COCKTAILS);
    CHECK(test, vc_listed_menu() && rename_cocktails(1, 2, POS_CATEGORY_FIELDS_ALL, 8));
    CHECK(test, vc_says(&renamed, "", "Requested; not yet on the POS.\n5 | Коктейли | 2 on sale, 0 retired | defaults: tax group 2, "
                                      "unit 1 | order 8 | no stand | change waiting"));
    CHECK(test, vc_says(&again, "", "Unchanged; the category already reads so.\n5 | Коктейли | 2 on sale, 0 retired | defaults: tax "
                                      "group 2, unit 1 | order 8 | no stand | change waiting"));
}

static void t_an_update_on_a_waiting_add_shows_in_the_add(ctest_t *test) {
    pos_answered_categories renamed = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_CHANGED, POS_GROUP_LOCAL + 1u);
    CHECK(test, vc_listed_menu() && add_summer("Лято"));
    CHECK(test, vc_says(&renamed, "", "Requested; not yet on the POS.\nnew-1 | Лято | 0 on sale, 0 retired | no defaults | order 12 | "
                                      "no stand | change waiting | empty"));
}

static void t_a_failed_change_shows_its_reason(ctest_t *test) {
    pos_answered_categories again = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_UNCHANGED, VC_HOT);
    vc_category_spec spec = {.change = 1, .rev = 1, .group = VC_HOT, .order = 6, .kind = POS_CHANGE_UPDATE,
                             .mask = POS_CATEGORY_FIELD_ORDER};
    CHECK(test, vc_listed_menu() && vc_category_update(&spec) && vc_category_failed(1, ""));
    CHECK(test, vc_says(&again, "", "Unchanged; the category already reads so.\n7 | Hot drinks | 2 on sale, 0 retired | defaults: tax "
                                      "group 2, unit 1 | order 4 | no stand | last change failed: no reason given"));
    CHECK(test, vc_category_failed(1, "Locked by the fake POS"));
    CHECK(test, vc_says(&again, "", "Unchanged; the category already reads so.\n7 | Hot drinks | 2 on sale, 0 retired | defaults: tax "
                                      "group 2, unit 1 | order 4 | no stand | last change failed: Locked by the fake POS"));
}

static void t_a_removed_refused_add_is_told_without_a_line(ctest_t *test) {
    pos_answered_categories dropped = category_answer(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_DROPPED, POS_GROUP_LOCAL + 1u);
    CHECK(test, vc_listed_menu() && add_summer("Лятно меню") && vc_category_failed(1, "Group name refused"));
    CHECK(test, vc_says(&dropped, "", "Removed; the POS had refused to add it, so it never reached the POS."));
}

static void t_a_changed_answer_for_a_lost_category_prints_the_head(ctest_t *test) {
    pos_answered_categories changed = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_CHANGED, 999);
    pos_answered_categories unchanged = category_answer(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_UNCHANGED, 0);
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_says(&changed, "", "Requested; not yet on the POS.\n"));
    CHECK(test, vc_says(&unchanged, "", "Unchanged; the category already reads so.\n"));
}

CTEST_SUITE("view_categories_write",
            {"an_add_is_requested_and_numbered_new", t_an_add_is_requested_and_numbered_new},
            {"an_add_on_an_empty_mirror_is_listed", t_an_add_on_an_empty_mirror_is_listed},
            {"an_applied_add_takes_the_pos_id_and_keeps_new_working", t_an_applied_add_takes_the_pos_id_and_keeps_new_working},
            {"a_rename_waits_and_shows_on_the_line", t_a_rename_waits_and_shows_on_the_line},
            {"a_re_order_and_a_rename_show_as_one_change", t_a_re_order_and_a_rename_show_as_one_change},
            {"an_update_on_a_waiting_add_shows_in_the_add", t_an_update_on_a_waiting_add_shows_in_the_add},
            {"a_failed_change_shows_its_reason", t_a_failed_change_shows_its_reason},
            {"a_removed_refused_add_is_told_without_a_line", t_a_removed_refused_add_is_told_without_a_line},
            {"a_changed_answer_for_a_lost_category_prints_the_head", t_a_changed_answer_for_a_lost_category_prints_the_head})
