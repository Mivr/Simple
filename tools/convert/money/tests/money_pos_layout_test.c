#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/catalog.h"
#include "tools/convert/money/old/old_pos.h"

static void t_pos_kinds_match_the_old(ctest_t *test) {
    static const uint16_t OLD[OLD_POS_FACTS] = {
        OLD_POS_ITEM_SET, OLD_POS_ITEM_NAMED, OLD_POS_ITEM_GONE, OLD_POS_ITEM_DROPPED, OLD_POS_GROUP_SET,
        OLD_POS_GROUP_DROPPED, OLD_POS_CHANGE_SET, OLD_POS_CHANGE_NAMED, OLD_POS_CHANGE_APPLIED, OLD_POS_CHANGE_FAILED,
        OLD_POS_REJECTED, OLD_POS_CATEGORY_SET, OLD_POS_CATEGORY_GONE, OLD_POS_CATEGORY_CHANGE_SET,
        OLD_POS_CATEGORY_APPLIED, OLD_POS_CATEGORY_FAILED, OLD_POS_CATEGORY_DROPPED};
    static const uint16_t CLUB[OLD_POS_FACTS] = {
        POS_ITEM_SET, POS_ITEM_NAMED, POS_ITEM_GONE, POS_ITEM_DROPPED, POS_GROUP_SET, POS_GROUP_DROPPED, POS_CHANGE_SET,
        POS_CHANGE_NAMED, POS_CHANGE_APPLIED, POS_CHANGE_FAILED, POS_REJECTED, POS_CATEGORY_SET, POS_CATEGORY_GONE,
        POS_CATEGORY_CHANGE_SET, POS_CATEGORY_APPLIED, POS_CATEGORY_FAILED, POS_CATEGORY_DROPPED};
    for (uint32_t index = 0; index < OLD_POS_FACTS; index++) CHECK_EQ_U64(test, OLD[index], CLUB[index]);
    CHECK_EQ_U64(test, OLD_POS_PUT_ITEM, POS_PUT_ITEM);
    CHECK_EQ_U64(test, OLD_POS_REQUEST_CATEGORY_DISCARD, POS_REQUEST_CATEGORY_DISCARD);
}

static void t_pos_item_and_group_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_pos_item_set_t), sizeof(pos_item_set_t));
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, price_cents), offsetof(pos_item_set_t, price_cents));
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, groups), offsetof(pos_item_set_t, groups));
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, n_groups), offsetof(pos_item_set_t, n_groups));
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, inv), offsetof(pos_item_set_t, inv));
    CHECK_EQ_U64(test, offsetof(old_pos_item_set_t, reserved), offsetof(pos_item_set_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_pos_item_named_t), sizeof(pos_item_named_t));
    CHECK_EQ_U64(test, offsetof(old_pos_item_named_t, name), offsetof(pos_item_named_t, name));
    CHECK_EQ_U64(test, sizeof(old_pos_group_t), sizeof(pos_group_t));
    CHECK_EQ_U64(test, offsetof(old_pos_group_t, name), offsetof(pos_group_t, name));
    CHECK_EQ_U64(test, sizeof(old_pos_key_t), sizeof(pos_key_t));
    CHECK_EQ_U64(test, sizeof(old_pos_group_id_t), sizeof(pos_group_id_t));
    CHECK_EQ_U64(test, sizeof(old_pos_failure_t), sizeof(pos_failure_t));
    CHECK_EQ_U64(test, offsetof(old_pos_failure_t, reason), offsetof(pos_failure_t, reason));
}

static void t_pos_change_and_category_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_pos_change_set_t), sizeof(pos_change_set_t));
    CHECK_EQ_U64(test, offsetof(old_pos_change_set_t, price_cents), offsetof(pos_change_set_t, price_cents));
    CHECK_EQ_U64(test, offsetof(old_pos_change_set_t, kind), offsetof(pos_change_set_t, kind));
    CHECK_EQ_U64(test, sizeof(old_pos_change_named_t), sizeof(pos_change_named_t));
    CHECK_EQ_U64(test, sizeof(old_pos_change_applied_t), sizeof(pos_change_applied_t));
    CHECK_EQ_U64(test, offsetof(old_pos_change_applied_t, outcome), offsetof(pos_change_applied_t, outcome));
    CHECK_EQ_U64(test, sizeof(old_pos_rejected_t), sizeof(pos_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_pos_rejected_t, key), offsetof(pos_rejected_t, key));
    CHECK_EQ_U64(test, offsetof(old_pos_rejected_t, reserved2), offsetof(pos_rejected_t, reserved2));
    CHECK_EQ_U64(test, sizeof(old_pos_category_set_t), sizeof(pos_category_set_t));
    CHECK_EQ_U64(test, offsetof(old_pos_category_set_t, stand_name), offsetof(pos_category_set_t, stand_name));
    CHECK_EQ_U64(test, sizeof(old_pos_category_change_set_t), sizeof(pos_category_change_set_t));
    CHECK_EQ_U64(test, offsetof(old_pos_category_change_set_t, name), offsetof(pos_category_change_set_t, name));
    CHECK_EQ_U64(test, sizeof(old_pos_category_applied_t), sizeof(pos_category_applied_t));
    CHECK_EQ_U64(test, offsetof(old_pos_category_applied_t, outcome), offsetof(pos_category_applied_t, outcome));
}

CTEST_SUITE("money_convert_pos_layout", {"pos_kinds_match_the_old", t_pos_kinds_match_the_old},
            {"pos_item_and_group_layouts_match_the_old", t_pos_item_and_group_layouts_match_the_old},
            {"pos_change_and_category_layouts_match_the_old", t_pos_change_and_category_layouts_match_the_old})
