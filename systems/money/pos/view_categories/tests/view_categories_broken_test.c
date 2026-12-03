#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

static const char unavailable[] = "the catalog is not available";

static bool direct_says(const pos_answered_categories *answered, const char *tail, const items_menu *menu, bool with_scratch) {
    vc_direct_input input = {.answered = answered, .tail = (const unsigned char *)tail, .tail_bytes = (uint32_t)strlen(tail),
                             .menu = menu, .with_scratch = with_scratch};
    const vc_direct_run *run = vc_direct(&input);
    core_str_t shown;
    bool is_error = false;
    if (!vc_direct_text(run, &shown, &is_error) || !is_error) return false;
    return shown.len == sizeof unavailable - 1u && memcmp(shown.ptr, unavailable, shown.len) == 0;
}

static bool broken_through_the_kit(const pos_answered_categories *answered, const char *tail) {
    return vc_says_error(answered, tail, unavailable);
}

static void t_the_texts_of_the_ask_are_shown_as_they_are(ctest_t *test) {
    pos_answered_categories refused = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_BAD_ARGUMENTS);
    pos_answered_categories broken = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_BROKEN);
    CHECK(test, vc_menu());
    CHECK(test, vc_says_error(&refused, "give at least one of name and order", "give at least one of name and order"));
    CHECK(test, vc_says_error(&broken, unavailable, unavailable));
    refused.call.ticket.tool = POS_TOOL_REMOVE_CATEGORY;
    CHECK(test, vc_says_error(&refused, "unknown category; list_categories shows them", "unknown category; list_categories shows them"));
}

static void t_a_text_outcome_without_a_text_is_broken(ctest_t *test) {
    pos_answered_categories refused = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_BAD_ARGUMENTS);
    pos_answered_categories broken = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_BROKEN);
    CHECK(test, vc_menu());
    CHECK(test, broken_through_the_kit(&refused, "") && broken_through_the_kit(&broken, ""));
}

static void t_a_tool_that_is_not_a_category_tool_is_broken(ctest_t *test) {
    static const uint16_t tools[] = {POS_TOOL_LIST_PRODUCTS, POS_TOOL_ADD_PRODUCT, POS_TOOL_UPDATE_PRODUCT, POS_TOOL_REMOVE_PRODUCT,
                                     POS_TOOL_RESTORE_PRODUCT, POS_TOOL_GET_PRODUCT_CHANGE, POS_TOOLS, 159};
    CHECK(test, vc_menu());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        pos_answered_categories answered = vc_answered(tools[index], POS_OUTCOME_READ);
        CHECK(test, broken_through_the_kit(&answered, ""));
    }
}

static void t_an_outcome_a_tool_cannot_give_is_broken(ctest_t *test) {
    static const uint8_t outcomes[] = {0, POS_OUTCOME_READ, POS_OUTCOME_CHANGED, POS_OUTCOME_UNCHANGED, POS_OUTCOME_REFUSED,
                                       POS_OUTCOME_DROPPED, POS_OUTCOME_NOT_REMOVABLE, 9, 255};
    pos_answered_categories list = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_CHANGED);
    pos_answered_categories add = vc_answered(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_UNCHANGED);
    pos_answered_categories update = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_DROPPED);
    pos_answered_categories read = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_READ);
    CHECK(test, vc_listed_menu());
    CHECK(test, broken_through_the_kit(&list, "") && broken_through_the_kit(&add, "") && broken_through_the_kit(&update, ""));
    CHECK(test, broken_through_the_kit(&read, ""));
    for (size_t index = 0; index < sizeof outcomes; index++) {
        pos_answered_categories answered = vc_answered(POS_TOOL_ADD_CATEGORY, outcomes[index]);
        if (outcomes[index] == POS_OUTCOME_CHANGED || outcomes[index] == POS_OUTCOME_REFUSED) continue;
        CHECK(test, broken_through_the_kit(&answered, ""));
    }
}

static void t_a_removal_gives_only_what_the_ask_and_changes_can(ctest_t *test) {
    pos_answered_categories changed = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_CHANGED);
    pos_answered_categories unchanged = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_UNCHANGED);
    pos_answered_categories kept = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_NOT_REMOVABLE);
    pos_answered_categories listed = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_REFUSED);
    CHECK(test, vc_listed_menu());
    kept.group = VC_COCKTAILS;
    kept.reason = POS_REMOVE_HOLDING;
    CHECK(test, broken_through_the_kit(&changed, "") && broken_through_the_kit(&unchanged, ""));
    CHECK(test, broken_through_the_kit(&kept, "") && broken_through_the_kit(&listed, ""));
}

static void t_a_tail_where_none_belongs_is_broken(ctest_t *test) {
    pos_answered_categories list = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ);
    pos_answered_categories changed = vc_answered(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_CHANGED);
    pos_answered_categories refused = vc_answered(POS_TOOL_ADD_CATEGORY, POS_OUTCOME_REFUSED);
    CHECK(test, vc_menu());
    CHECK(test, broken_through_the_kit(&list, "text") && broken_through_the_kit(&changed, "text"));
    CHECK(test, broken_through_the_kit(&refused, "text"));
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    pos_answered_categories answered = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ);
    CHECK(test, vc_menu());
    answered.text_bytes = 3;
    CHECK(test, direct_says(&answered, "", vc_image(), true));
    answered.text_bytes = 0;
    CHECK(test, direct_says(&answered, "ab", vc_image(), true));
    answered.outcome = POS_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = 1;
    CHECK(test, direct_says(&answered, "ab", vc_image(), true));
}

static void t_a_missing_menu_or_scratch_is_broken(ctest_t *test) {
    pos_answered_categories answered = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ);
    CHECK(test, vc_menu());
    CHECK(test, direct_says(&answered, "", NULL, true));
    CHECK(test, direct_says(&answered, "", vc_image(), false));
}

static void t_a_category_that_cannot_be_kept_is_told_as_broken(ctest_t *test) {
    pos_answered_categories answered = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_NOT_REMOVABLE);
    CHECK(test, vc_listed_menu());
    answered.group = 999;
    answered.reason = POS_REMOVE_HOLDING;
    CHECK(test, broken_through_the_kit(&answered, ""));
    answered.group = VC_COCKTAILS;
    answered.reason = 0;
    CHECK(test, broken_through_the_kit(&answered, ""));
    answered.reason = POS_REMOVE_HOLDING + 1;
    CHECK(test, broken_through_the_kit(&answered, ""));
    answered.reason = 255;
    CHECK(test, broken_through_the_kit(&answered, ""));
}

static void t_stored_extremes_are_printed_not_trusted(ctest_t *test) {
    pos_answered_categories changed = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_CHANGED);
    pos_answered_categories refused = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_REFUSED);
    pos_answered_categories gone = vc_answered(POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_REFUSED);
    CHECK(test, vc_listed_menu());
    changed.group = UINT32_MAX;
    CHECK(test, vc_says(&changed, "", "Requested; not yet on the POS.\n"));
    refused.reason = 255;
    refused.group = UINT32_MAX;
    refused.other = UINT32_MAX;
    CHECK(test, vc_says_error(&refused, "", "Refused: the catalog did not accept the request (reason 255)."));
    gone.reason = POS_REJECT_CATEGORY_GONE;
    gone.group = UINT32_MAX;
    CHECK(test, vc_says_error(&gone, "", "Refused: category new-2147483647 is gone from the POS."));
    gone.other = POS_GROUP_LOCAL;
    CHECK(test, vc_says_error(&gone, "", "Refused: category new-0 is gone from the POS."));
}

CTEST_SUITE("view_categories_broken",
            {"the_texts_of_the_ask_are_shown_as_they_are", t_the_texts_of_the_ask_are_shown_as_they_are},
            {"a_text_outcome_without_a_text_is_broken", t_a_text_outcome_without_a_text_is_broken},
            {"a_tool_that_is_not_a_category_tool_is_broken", t_a_tool_that_is_not_a_category_tool_is_broken},
            {"an_outcome_a_tool_cannot_give_is_broken", t_an_outcome_a_tool_cannot_give_is_broken},
            {"a_removal_gives_only_what_the_ask_and_changes_can", t_a_removal_gives_only_what_the_ask_and_changes_can},
            {"a_tail_where_none_belongs_is_broken", t_a_tail_where_none_belongs_is_broken},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_missing_menu_or_scratch_is_broken", t_a_missing_menu_or_scratch_is_broken},
            {"a_category_that_cannot_be_kept_is_told_as_broken", t_a_category_that_cannot_be_kept_is_told_as_broken},
            {"stored_extremes_are_printed_not_trusted", t_stored_extremes_are_printed_not_trusted})
