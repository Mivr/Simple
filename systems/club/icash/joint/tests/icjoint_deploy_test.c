#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    OLD_EXCHANGES = 125,
    PUSH_AT = IJ_NOW + 300,
    PUSH_EXCHANGES = 3,
    RESTART_AT = IJ_NOW + 600,
    FIRST_PULL_EXCHANGES = 7,
    SECOND_PULL_EXCHANGES = 6,
    SECOND_AT = RESTART_AT + 100,
    ADD_GROUP = 3,
    PRODUCT_PART = offsetof(pos_slice_t, categories),
    LAST_OLD_FACT = 0x074A,
    LAST_CATALOG_ID = 0x07FF
};

static unsigned char g_before[sizeof(pos_slice_t)];
static pos_item_t g_items[POS_ITEMS_CAP];

static bool zero_bytes(const void *bytes, size_t count) {
    const unsigned char *at = bytes;
    for (size_t index = 0; index < count; index++) {
        if (at[index] != 0) return false;
    }
    return true;
}

static bool old_run(ctest_t *t) {
    CHECK(t, ij_open(IJ_CONFIG_FULL));
    ij_seed();
    ij_pos.groups_off = true;
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW, PUSH_AT), OLD_EXCHANGES);
    CHECK(t, ij_request_add("Нов коктейл", 990, ADD_GROUP) != 0);
    CHECK_EQ_U64(t, ij_ticks(PUSH_AT, RESTART_AT), PUSH_EXCHANGES);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ADD], 1);
    CHECK_EQ_U64(t, ij_items_not_on_pos(), 0);
    CHECK_EQ_U64(t, ij_facts_between(LAST_OLD_FACT + 1, LAST_CATALOG_ID), 0);
    CHECK_EQ_U64(t, ij_sync()->groups_listed, 0);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_UNKNOWN], 2);
    return ij_pos.served[IJ_M_ADD] == 1;
}

static bool category_unknown_yet(uint32_t group) {
    pos_category_info_t info;
    if (!pos_category(ij_catalog(), group, &info)) return false;
    return !info.order_known && (info.flags & POS_CATEGORY_FLAG_LISTED) == 0 && info.sync == POS_SYNC_NONE;
}

static size_t categories_unknown_yet(void) {
    size_t count = 0;
    for (uint32_t group = 1; group <= IJ_GROUPS; group++) count += category_unknown_yet(group) ? 1u : 0u;
    return count;
}

static void t_a_log_from_before_the_change_replays_to_the_same_products(ctest_t *t) {
    CHECK(t, old_run(t));
    memcpy(g_before, ij_catalog(), sizeof g_before);
    CHECK(t, ij_restart());
    CHECK_EQ_MEM(t, ij_catalog(), PRODUCT_PART, g_before, PRODUCT_PART);
    CHECK(t, zero_bytes(&ij_catalog()->categories, sizeof ij_catalog()->categories));
    CHECK_EQ_U64(t, categories_unknown_yet(), IJ_GROUPS);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static void t_the_first_pull_after_it_lists_the_categories_and_nothing_else(ctest_t *t) {
    size_t sets, groups, catalog;
    CHECK(t, old_run(t));
    CHECK(t, ij_restart());
    memcpy(g_items, ij_catalog()->items, sizeof g_items);
    ij_pos.groups_off = false;
    CHECK(t, ij_group_new("Празна", 0) != NULL);
    sets = ij_facts_of(POS_CATEGORY_SET);
    groups = ij_facts_of(POS_GROUP_SET);
    catalog = ij_facts_between(POS_ITEM_SET, LAST_CATALOG_ID);
    CHECK_EQ_U64(t, ij_ticks(RESTART_AT, SECOND_AT), FIRST_PULL_EXCHANGES);
    CHECK_EQ_U64(t, ij_facts_of(POS_CATEGORY_SET), sets + IJ_GROUPS + 1);
    CHECK_EQ_U64(t, ij_facts_of(POS_GROUP_SET), groups + 1);
    CHECK_EQ_U64(t, ij_facts_between(POS_ITEM_SET, LAST_CATALOG_ID), catalog + IJ_GROUPS + 2);
    CHECK_EQ_MEM(t, ij_catalog()->items, sizeof g_items, g_items, sizeof g_items);
    CHECK_EQ_U64(t, ij_category_mismatches(), 0);
    catalog = ij_facts_between(POS_ITEM_SET, LAST_CATALOG_ID);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(SECOND_AT, SECOND_AT + 100), SECOND_PULL_EXCHANGES);
    CHECK_EQ_U64(t, ij_pos.exchanges, OLD_EXCHANGES + PUSH_EXCHANGES + FIRST_PULL_EXCHANGES + SECOND_PULL_EXCHANGES);
    CHECK_EQ_U64(t, ij_facts_between(POS_ITEM_SET, LAST_CATALOG_ID), catalog);
    CHECK_EQ_U64(t, ij_pos.trap_calls, 0);
    CHECK(t, ij_quiet());
}

CTEST_SUITE("icjoint_deploy",
            {"a_log_from_before_the_change_replays_to_the_same_products",
             t_a_log_from_before_the_change_replays_to_the_same_products},
            {"the_first_pull_after_it_lists_the_categories_and_nothing_else",
             t_the_first_pull_after_it_lists_the_categories_and_nothing_else})
