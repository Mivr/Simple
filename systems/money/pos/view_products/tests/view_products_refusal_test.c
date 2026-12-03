#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static pos_answered_products refused(uint16_t tool, uint8_t reason) {
    pos_answered_products answered = vp_answered(tool, POS_OUTCOME_REFUSED);
    answered.reason = reason;
    return answered;
}

static bool refusal_is(const pos_answered_products *answered, const char *text) {
    return vp_says_error(answered, "", text);
}

static void t_an_add_with_a_name_taken_in_the_category_is_refused(ctest_t *test) {
    pos_answered_products add = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_DUPLICATE_NAME);
    pos_answered_products update = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_DUPLICATE_NAME);
    CHECK(test, vp_menu());
    add.other = vp_key_of(17);
    update.other = add.other;
    update.key = vp_key_of(18);
    CHECK(test, refusal_is(&add, "Refused: 17 in Cocktails already has that name.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
    CHECK(test, refusal_is(&update, "Refused: 17 in Cocktails already has that name.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
}

static void t_restoring_into_a_taken_name_is_refused_with_cyrillic_folding(ctest_t *test) {
    vp_change_spec spec = {.change = 1, .rev = 1, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .price_cents = 260,
                           .group = VP_SOFT, .name = "АЙРЯН"};
    pos_answered_products answered = refused(POS_TOOL_RESTORE_PRODUCT, POS_REJECT_DUPLICATE_NAME);
    CHECK(test, vp_menu() && vp_change(&spec));
    answered.other = 8;
    CHECK(test, refusal_is(&answered, "Refused: new-8 in Soft drinks already has that name.\n"
                                   "new-8 | АЙРЯН | 2.60 EUR | Soft drinks | on sale | change waiting"));
}

static void t_a_category_without_a_product_on_the_pos_has_no_defaults(ctest_t *test) {
    pos_answered_products answered = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_NO_DEFAULTS);
    CHECK(test, vp_menu());
    answered.group = VP_SPECIALS;
    CHECK(test, refusal_is(&answered,
                        "Refused: no product of Specials is on the POS to copy the tax group and unit from; give tax_group "
                        "and unit (list_categories shows the values in use)."));
    answered.group = 99;
    CHECK(test, refusal_is(&answered,
                        "Refused: no product of group 99 is on the POS to copy the tax group and unit from; give tax_group "
                        "and unit (list_categories shows the values in use)."));
}

static void t_a_tax_group_or_unit_nobody_uses_is_refused(ctest_t *test) {
    pos_answered_products tax = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_UNKNOWN_TAX_GROUP);
    pos_answered_products unit = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_UNKNOWN_UNIT);
    CHECK(test, vp_menu());
    tax.tax_group = 9;
    unit.unit = 5;
    CHECK(test, refusal_is(&tax, "Refused: no product on the POS uses tax group 9; list_categories shows the values in use."));
    CHECK(test, refusal_is(&unit, "Refused: no product on the POS uses unit 5; list_categories shows the values in use."));
}

static void t_deleted_and_gone_products_cannot_be_changed(ctest_t *test) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    pos_answered_products first = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_NOT_ON_POS);
    pos_answered_products second = refused(POS_TOOL_RESTORE_PRODUCT, POS_REJECT_NOT_ON_POS);
    CHECK(test, vp_menu());
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_put(&deleted, "Old punch") && vp_item(80, 350, VP_SPECIALS, "Summer punch") && vp_pull_complete(75, 1));
    first.key = vp_key_of(70);
    second.key = vp_key_of(80);
    CHECK(test, refusal_is(&first, "Refused: 70 is deleted on the POS and cannot be changed here."));
    CHECK(test, refusal_is(&second, "Refused: 80 is gone from the POS and cannot be changed here."));
}

static void t_a_product_the_menu_does_not_hold_cannot_be_changed(ctest_t *test) {
    pos_answered_products answered = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_NOT_ON_POS);
    CHECK(test, vp_menu());
    answered.key = 999;
    CHECK(test, refusal_is(&answered, "Refused: the product is not on the POS and cannot be changed here."));
}

static void t_a_full_catalog_refuses_an_add(ctest_t *test) {
    pos_answered_products answered = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_ITEMS_FULL);
    CHECK(test, vp_menu());
    CHECK(test, refusal_is(&answered, "Refused: the catalog holds 512 products, the most it can."));
}

static void t_a_full_change_table_refuses_one_more_change(ctest_t *test) {
    pos_answered_products answered = refused(POS_TOOL_REMOVE_PRODUCT, POS_REJECT_CHANGES_FULL);
    CHECK(test, vp_menu());
    CHECK(test, refusal_is(&answered, "Refused: 256 changes are waiting or failed, the most the catalog holds; get_product_change lists them."));
}

static void t_a_gone_category_is_named_by_its_number(ctest_t *test) {
    pos_answered_products answered = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_CATEGORY_GONE);
    CHECK(test, vp_menu());
    answered.group = VP_SPECIALS;
    CHECK(test, refusal_is(&answered, "Refused: category 15 is gone from the POS."));
    answered.group = POS_GROUP_LOCAL + 2u;
    CHECK(test, refusal_is(&answered, "Refused: category new-2 is gone from the POS."));
}

static void t_refusals_the_tool_prevents_still_read_plainly(ctest_t *test) {
    pos_answered_products name = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_BAD_NAME);
    pos_answered_products price = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_BAD_PRICE);
    pos_answered_products item = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_UNKNOWN_ITEM);
    pos_answered_products group = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_UNKNOWN_GROUP);
    CHECK(test, vp_menu());
    CHECK(test, refusal_is(&name, "Refused: the name is not valid text."));
    CHECK(test, refusal_is(&price, "Refused: the price must be from 0.00 to 1000.00 EUR."));
    CHECK(test, refusal_is(&item, "Refused: unknown product."));
    CHECK(test, refusal_is(&group, "Refused: unknown category."));
}

static void t_any_other_reason_is_given_by_its_code(ctest_t *test) {
    pos_answered_products command = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_BAD_COMMAND);
    pos_answered_products stale = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_STALE);
    pos_answered_products last = refused(POS_TOOL_UPDATE_PRODUCT, POS_REJECT_NOT_DISCARDABLE);
    pos_answered_products none = refused(POS_TOOL_UPDATE_PRODUCT, 0);
    CHECK(test, vp_menu());
    CHECK(test, refusal_is(&command, "Refused: the catalog did not accept the request (reason 4)."));
    CHECK(test, refusal_is(&stale, "Refused: the catalog did not accept the request (reason 16)."));
    CHECK(test, refusal_is(&last, "Refused: the catalog did not accept the request (reason 23)."));
    CHECK(test, refusal_is(&none, "Refused: the catalog did not accept the request (reason 0)."));
}

static void t_a_duplicate_whose_other_product_is_unknown_still_reads(ctest_t *test) {
    pos_answered_products answered = refused(POS_TOOL_ADD_PRODUCT, POS_REJECT_DUPLICATE_NAME);
    CHECK(test, vp_menu());
    answered.other = 999;
    CHECK(test, refusal_is(&answered, "Refused: another product of that category already has that name."));
    answered.other = 0;
    CHECK(test, refusal_is(&answered, "Refused: another product of that category already has that name."));
}

CTEST_SUITE("view_products_refusal",
            {"an_add_with_a_name_taken_in_the_category_is_refused",
             t_an_add_with_a_name_taken_in_the_category_is_refused},
            {"restoring_into_a_taken_name_is_refused_with_cyrillic_folding",
             t_restoring_into_a_taken_name_is_refused_with_cyrillic_folding},
            {"a_category_without_a_product_on_the_pos_has_no_defaults",
             t_a_category_without_a_product_on_the_pos_has_no_defaults},
            {"a_tax_group_or_unit_nobody_uses_is_refused", t_a_tax_group_or_unit_nobody_uses_is_refused},
            {"deleted_and_gone_products_cannot_be_changed", t_deleted_and_gone_products_cannot_be_changed},
            {"a_product_the_menu_does_not_hold_cannot_be_changed", t_a_product_the_menu_does_not_hold_cannot_be_changed},
            {"a_full_catalog_refuses_an_add", t_a_full_catalog_refuses_an_add},
            {"a_full_change_table_refuses_one_more_change", t_a_full_change_table_refuses_one_more_change},
            {"a_gone_category_is_named_by_its_number", t_a_gone_category_is_named_by_its_number},
            {"refusals_the_tool_prevents_still_read_plainly", t_refusals_the_tool_prevents_still_read_plainly},
            {"any_other_reason_is_given_by_its_code", t_any_other_reason_is_given_by_its_code},
            {"a_duplicate_whose_other_product_is_unknown_still_reads",
             t_a_duplicate_whose_other_product_is_unknown_still_reads})
