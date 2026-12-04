#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

static const char hot[] =
    "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS";
static const char door[] =
    "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS";

static pos_answered_categories refusal(uint16_t tool, uint8_t reason, uint32_t group, uint32_t other) {
    pos_answered_categories answered = vc_answered(tool, POS_OUTCOME_REFUSED);
    answered.reason = reason;
    answered.group = group;
    answered.other = other;
    return answered;
}

static bool refused_with(const pos_answered_categories *answered, const char *expected) {
    return vc_says_error(answered, "", expected);
}

static void t_a_duplicate_name_is_refused_with_the_other_category(ctest_t *test) {
    pos_answered_categories added = refusal(POS_TOOL_ADD_CATEGORY, POS_REJECT_DUPLICATE_NAME, 0, VC_HOT);
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_DUPLICATE_NAME, VC_COCKTAILS, VC_HOT);
    pos_answered_categories entry = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_DUPLICATE_NAME, VC_COCKTAILS, VC_DOOR);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&added, vc_joined((const char *const[]){"Refused: category 7 already has that name.", hot}, 2)));
    CHECK(test, refused_with(&updated, vc_joined((const char *const[]){"Refused: category 7 already has that name.", hot}, 2)));
    CHECK(test, refused_with(&entry, vc_joined((const char *const[]){"Refused: category 12 already has that name.", door}, 2)));
}

static void t_a_duplicate_of_a_waiting_add_shows_its_line(ctest_t *test) {
    pos_answered_categories added = refusal(POS_TOOL_ADD_CATEGORY, POS_REJECT_DUPLICATE_NAME, 0, POS_GROUP_LOCAL + 1u);
    vc_category_spec spec = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + 1u, .order = 12, .kind = POS_CHANGE_ADD,
                             .mask = POS_CATEGORY_FIELDS_ALL, .name = "Лятно меню"};
    CHECK(test, vc_listed_menu() && vc_category_update(&spec));
    CHECK(test, refused_with(&added, "Refused: category new-1 already has that name.\nnew-1 | Лятно меню | 0 on sale, 0 retired | no "
                                     "defaults | order 12 | no stand | change waiting | empty"));
}

static void t_a_duplicate_of_a_lost_category_has_no_line(ctest_t *test) {
    pos_answered_categories added = refusal(POS_TOOL_ADD_CATEGORY, POS_REJECT_DUPLICATE_NAME, 0, 999);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&added, "Refused: category 999 already has that name.\n"));
}

static void t_a_locked_category_is_refused_with_the_reason(ctest_t *test) {
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_LOCKED, VC_DOOR, 0);
    pos_answered_categories named = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_LOCKED, VC_DOOR, VC_HOT);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&updated, "Refused: category 12 has settings on the POS that a change sent from here would erase (a "
                                       "remark, a picture, accounting codes or a stand); change it in the POS back office."));
    CHECK(test, vc_says_error(&named, "", "Refused: category 7 has settings on the POS that a change sent from here would erase (a "
                                          "remark, a picture, accounting codes or a stand); change it in the POS back office."));
}

static void t_a_cut_pos_name_needs_a_new_name(ctest_t *test) {
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_NAME_CUT, 33, 0);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&updated, "Refused: the POS name of category 33 is longer than 56 bytes and a change sent from here "
                                       "would cut it; give a new name as well, or change it in the POS back office."));
}

static void t_a_gone_category_is_refused_by_every_writing_tool(ctest_t *test) {
    static const char gone[] = "Refused: category 15 is gone from the POS.";
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_GONE, 15, 0);
    pos_answered_categories removed = refusal(POS_TOOL_REMOVE_CATEGORY, POS_REJECT_CATEGORY_GONE, 15, 0);
    pos_answered_categories local = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_GONE, POS_GROUP_LOCAL + 3u, 0);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&updated, gone) && refused_with(&removed, gone));
    CHECK(test, refused_with(&local, "Refused: category new-3 is gone from the POS."));
}

static void t_every_category_refusal_has_its_text(ctest_t *test) {
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, 0, VC_COCKTAILS, 0);
    CHECK(test, vc_listed_menu());
    updated.reason = POS_REJECT_BAD_NAME;
    CHECK(test, refused_with(&updated, "Refused: the name is not valid text."));
    updated.reason = POS_REJECT_BAD_ORDER;
    CHECK(test, refused_with(&updated, "Refused: the order must be a whole number from 0 to 9999."));
    updated.reason = POS_REJECT_UNKNOWN_GROUP;
    CHECK(test, refused_with(&updated, "Refused: unknown category."));
    updated.reason = POS_REJECT_GROUPS_FULL;
    CHECK(test, refused_with(&updated, "Refused: the catalog holds 64 categories, the most it can."));
    updated.reason = POS_REJECT_CATEGORY_GONE;
    CHECK(test, refused_with(&updated, "Refused: category 5 is gone from the POS."));
}

static void t_a_reason_the_view_does_not_name_is_told_by_number(ctest_t *test) {
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CHANGES_FULL, VC_COCKTAILS, 0);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&updated, "Refused: the catalog did not accept the request (reason 3)."));
    updated.reason = POS_REJECT_STALE;
    CHECK(test, refused_with(&updated, "Refused: the catalog did not accept the request (reason 16)."));
    updated.reason = POS_REJECT_NOT_DISCARDABLE;
    CHECK(test, refused_with(&updated, "Refused: the catalog did not accept the request (reason 23)."));
    updated.reason = 255;
    CHECK(test, refused_with(&updated, "Refused: the catalog did not accept the request (reason 255)."));
}

static void t_the_named_category_wins_over_the_asked_one(ctest_t *test) {
    pos_answered_categories updated = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_GONE, VC_COCKTAILS, VC_HOT);
    pos_answered_categories asked = refusal(POS_TOOL_UPDATE_CATEGORY, POS_REJECT_CATEGORY_GONE, VC_COCKTAILS, 0);
    CHECK(test, vc_listed_menu());
    CHECK(test, refused_with(&updated, "Refused: category 7 is gone from the POS."));
    CHECK(test, refused_with(&asked, "Refused: category 5 is gone from the POS."));
}

CTEST_SUITE("view_categories_refusal",
            {"a_duplicate_name_is_refused_with_the_other_category", t_a_duplicate_name_is_refused_with_the_other_category},
            {"a_duplicate_of_a_waiting_add_shows_its_line", t_a_duplicate_of_a_waiting_add_shows_its_line},
            {"a_duplicate_of_a_lost_category_has_no_line", t_a_duplicate_of_a_lost_category_has_no_line},
            {"a_locked_category_is_refused_with_the_reason", t_a_locked_category_is_refused_with_the_reason},
            {"a_cut_pos_name_needs_a_new_name", t_a_cut_pos_name_needs_a_new_name},
            {"a_gone_category_is_refused_by_every_writing_tool", t_a_gone_category_is_refused_by_every_writing_tool},
            {"every_category_refusal_has_its_text", t_every_category_refusal_has_its_text},
            {"a_reason_the_view_does_not_name_is_told_by_number", t_a_reason_the_view_does_not_name_is_told_by_number},
            {"the_named_category_wins_over_the_asked_one", t_the_named_category_wins_over_the_asked_one})
