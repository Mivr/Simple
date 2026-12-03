#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static const char unavailable[] = "the catalog is not available";

static bool direct_says(const pos_answered_products *answered, const char *tail, const items_menu *menu, bool with_scratch) {
    vp_direct_input input = {.answered = answered, .tail = (const unsigned char *)tail, .tail_bytes = (uint32_t)strlen(tail),
                             .menu = menu, .with_scratch = with_scratch};
    const vp_direct_run *run = vp_direct(&input);
    core_str_t shown;
    bool is_error = false;
    if (!vp_direct_text(run, &shown, &is_error) || !is_error) return false;
    return shown.len == sizeof unavailable - 1u && memcmp(shown.ptr, unavailable, shown.len) == 0;
}

static bool broken_through_the_kit(const pos_answered_products *answered, const char *tail) {
    return vp_says_error(answered, tail, unavailable);
}

static void t_the_texts_of_the_ask_are_shown_as_they_are(ctest_t *t) {
    pos_answered_products refused = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_BAD_ARGUMENTS);
    pos_answered_products broken = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_BROKEN);
    CHECK(t, vp_menu());
    CHECK(t, vp_says_error(&refused, "unknown product_id; list_products shows the ids", "unknown product_id; list_products shows the ids"));
    CHECK(t, vp_says_error(&broken, unavailable, unavailable));
    refused.call.ticket.tool = POS_TOOL_ADD_PRODUCT;
    CHECK(t, vp_says_error(&refused, "give the price as price_eur or as price_cents", "give the price as price_eur or as price_cents"));
}

static void t_a_text_outcome_without_a_text_is_broken(ctest_t *t) {
    pos_answered_products refused = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_BAD_ARGUMENTS);
    pos_answered_products broken = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_BROKEN);
    CHECK(t, vp_menu());
    CHECK(t, broken_through_the_kit(&refused, "") && broken_through_the_kit(&broken, ""));
}

static void t_a_tool_that_is_not_a_product_tool_is_broken(ctest_t *t) {
    static const uint16_t tools[] = {POS_TOOL_LIST_CATEGORIES, POS_TOOL_ADD_CATEGORY, POS_TOOL_UPDATE_CATEGORY,
                                     POS_TOOL_REMOVE_CATEGORY, POS_TOOLS, 159};
    CHECK(t, vp_menu());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        pos_answered_products answered = vp_answered(tools[index], POS_OUTCOME_READ);
        CHECK(t, broken_through_the_kit(&answered, ""));
    }
}

static void t_an_outcome_a_tool_cannot_give_is_broken(ctest_t *t) {
    pos_answered_products list = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_CHANGED);
    pos_answered_products add = vp_answered(POS_TOOL_ADD_PRODUCT, POS_OUTCOME_UNCHANGED);
    pos_answered_products update = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_DROPPED);
    pos_answered_products read = vp_answered(POS_TOOL_REMOVE_PRODUCT, POS_OUTCOME_READ);
    CHECK(t, vp_menu());
    CHECK(t, broken_through_the_kit(&list, "") && broken_through_the_kit(&add, "") && broken_through_the_kit(&update, ""));
    CHECK(t, broken_through_the_kit(&read, ""));
    for (unsigned outcome = 0; outcome < 256u; outcome += outcome < 8u ? 1u : 247u) {
        pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, (uint8_t)outcome);
        bool allowed = outcome == POS_OUTCOME_READ || outcome == POS_OUTCOME_BAD_ARGUMENTS || outcome == POS_OUTCOME_BROKEN;
        if (!allowed) CHECK(t, broken_through_the_kit(&answered, ""));
    }
}

static void t_a_tail_where_none_belongs_is_broken(ctest_t *t) {
    pos_answered_products change = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    pos_answered_products changed = vp_answered(POS_TOOL_ADD_PRODUCT, POS_OUTCOME_CHANGED);
    pos_answered_products refused = vp_answered(POS_TOOL_ADD_PRODUCT, POS_OUTCOME_REFUSED);
    CHECK(t, vp_menu());
    CHECK(t, broken_through_the_kit(&change, "text") && broken_through_the_kit(&changed, "text"));
    CHECK(t, broken_through_the_kit(&refused, "text"));
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *t) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    CHECK(t, vp_menu());
    answered.text_bytes = 3;
    CHECK(t, direct_says(&answered, "", vp_image(), true));
    answered.text_bytes = 0;
    CHECK(t, direct_says(&answered, "ab", vp_image(), true));
    answered.outcome = POS_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = 1;
    CHECK(t, direct_says(&answered, "ab", vp_image(), true));
}

static void t_a_missing_menu_or_scratch_is_broken(ctest_t *t) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    CHECK(t, vp_menu());
    CHECK(t, direct_says(&answered, "", NULL, true));
    CHECK(t, direct_says(&answered, "", vp_image(), false));
}

static void t_a_product_the_menu_lost_is_told_as_broken(ctest_t *t) {
    pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    CHECK(t, vp_menu());
    answered.key = 999;
    CHECK(t, broken_through_the_kit(&answered, ""));
}

static void t_a_changed_answer_for_a_lost_product_prints_the_head(ctest_t *t) {
    pos_answered_products changed = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_CHANGED);
    pos_answered_products unchanged = vp_answered(POS_TOOL_UPDATE_PRODUCT, POS_OUTCOME_UNCHANGED);
    CHECK(t, vp_menu());
    changed.key = 999;
    unchanged.key = 0;
    CHECK(t, vp_says(&changed, "", "Requested; not yet on the POS.\n"));
    CHECK(t, vp_says(&unchanged, "", "Unchanged; the product already reads so.\n"));
}

static void t_stored_extremes_are_printed_not_trusted(ctest_t *t) {
    pos_answered_products list = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    pos_answered_products tax = vp_answered(POS_TOOL_ADD_PRODUCT, POS_OUTCOME_REFUSED);
    CHECK(t, vp_menu());
    list.group = UINT32_MAX;
    list.offset = UINT32_MAX;
    list.include_retired = 255;
    CHECK(t, vp_says(&list, "", "0 products."));
    list.group = 0;
    CHECK(t, vp_says(&list, "", "7 products."));
    tax.reason = POS_REJECT_UNKNOWN_TAX_GROUP;
    tax.tax_group = UINT32_MAX;
    CHECK(t, vp_says_error(&tax, "", "Refused: no product on the POS uses tax group 4294967295; list_categories shows the values in use."));
    tax.reason = 255;
    CHECK(t, vp_says_error(&tax, "", "Refused: the catalog did not accept the request (reason 255)."));
}

CTEST_SUITE("view_products_broken",
            {"the_texts_of_the_ask_are_shown_as_they_are", t_the_texts_of_the_ask_are_shown_as_they_are},
            {"a_text_outcome_without_a_text_is_broken", t_a_text_outcome_without_a_text_is_broken},
            {"a_tool_that_is_not_a_product_tool_is_broken", t_a_tool_that_is_not_a_product_tool_is_broken},
            {"an_outcome_a_tool_cannot_give_is_broken", t_an_outcome_a_tool_cannot_give_is_broken},
            {"a_tail_where_none_belongs_is_broken", t_a_tail_where_none_belongs_is_broken},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken},
            {"a_missing_menu_or_scratch_is_broken", t_a_missing_menu_or_scratch_is_broken},
            {"a_product_the_menu_lost_is_told_as_broken", t_a_product_the_menu_lost_is_told_as_broken},
            {"a_changed_answer_for_a_lost_product_prints_the_head",
             t_a_changed_answer_for_a_lost_product_prints_the_head},
            {"stored_extremes_are_printed_not_trusted", t_stored_extremes_are_printed_not_trusted})
