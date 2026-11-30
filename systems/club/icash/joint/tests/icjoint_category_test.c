#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    COLD_EXCHANGES = 6,
    AT = IJ_NOW + 300,
    LATER = AT + 100,
    NEW_GROUP = IJ_CATEGORIES + 1,
    NEW_ORDER = 7,
    OTHER_ORDER = 42,
    RENAMED_GROUP = 3,
    TAKEN_NAME_GROUP = 9,
    CHANGED_GROUP = 6,
    REMOVED_GROUP = 19,
    LOCKED_GROUP = 4,
    FIRST_EMPTY = IJ_CATEGORIES - IJ_EMPTY_CATEGORIES + 1,
    NEW_PRICE = 880
};

static const char k_new_name[] = "Нова категория";
static const char k_renamed[] = "Преименувана";

static bool cold_start(void) {
    if (!ij_open(IJ_CONFIG_FULL)) return false;
    ij_seed_categories();
    return ij_ticks(IJ_NOW, AT) == COLD_EXCHANGES;
}

static void check_mirror(ctest_t *t, uint32_t exchanges) {
    CHECK_EQ_U64(t, ij_category_mismatches(), 0);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_pos.trap_calls, 0);
    CHECK_EQ_U64(t, ij_pos.exchanges, exchanges);
}

static bool empty_category(uint32_t group) {
    pos_category_info_t info;
    return pos_category(ij_catalog(), group, &info) && info.empty;
}

static size_t catalog_facts(void) {
    return ij_facts_between(POS_ITEM_SET, POS_REJECTED) + ij_facts_between(POS_CATEGORY_SET, POS_CATEGORY_DROPPED);
}

static void t_a_cold_start_mirrors_twenty_categories_three_of_them_empty(ctest_t *t) {
    size_t empty = 0;
    CHECK(t, cold_start());
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_LOGIN], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUPS], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 1);
    CHECK_EQ_U64(t, ij_facts_of(POS_CATEGORY_SET), IJ_CATEGORIES);
    for (uint32_t group = 1; group <= IJ_CATEGORIES; group++) empty += empty_category(group) ? 1u : 0u;
    CHECK_EQ_U64(t, empty, IJ_EMPTY_CATEGORIES);
    CHECK(t, empty_category(FIRST_EMPTY));
    CHECK_EQ_U64(t, ij_sync()->groups_listed, 1);
    check_mirror(t, COLD_EXCHANGES);
    CHECK(t, ij_quiet());
}

static void t_a_second_pull_changes_nothing_and_appends_no_fact(ctest_t *t) {
    size_t facts, pos_facts;
    CHECK(t, cold_start());
    pos_facts = catalog_facts();
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 5);
    CHECK_EQ_U64(t, catalog_facts(), pos_facts);
    facts = ij_facts();
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(LATER, LATER + 100), 5);
    CHECK_EQ_U64(t, ij_facts(), facts);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUPS], 3);
    check_mirror(t, COLD_EXCHANGES + 5 + 5);
    CHECK(t, ij_quiet());
}

static bool added(ctest_t *t) {
    uint32_t local = ij_request_category_add(k_new_name, POS_CATEGORY_FIELDS_ALL, NEW_ORDER);
    CHECK(t, pos_group_is_local(local));
    CHECK_EQ_U64(t, ij_tick(AT), 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 1);
    CHECK_EQ_U64(t, ij_ticks(AT + 1, LATER), 2);
    return pos_category_of_key(ij_catalog(), 1) == NEW_GROUP;
}

static void t_a_category_added_here_reaches_the_pos_with_its_outside_id(ctest_t *t) {
    const ij_group_t *group;
    CHECK(t, cold_start());
    CHECK(t, added(t));
    group = ij_group_of(NEW_GROUP);
    CHECK(t, group != NULL);
    CHECK_EQ_STR(t, group != NULL ? group->name : NULL, k_new_name);
    CHECK_EQ_I64(t, group != NULL ? group->order : -1, NEW_ORDER);
    CHECK_EQ_U64(t, ij_pos.n_groups, IJ_CATEGORIES + 1);
    check_mirror(t, COLD_EXCHANGES + 3);
    CHECK(t, ij_quiet());
}

static void t_a_rename_keeps_the_order_on_the_pos(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK(t, added(t));
    CHECK(t, ij_request_category_change(NEW_GROUP, POS_CATEGORY_FIELD_NAME, 0, k_renamed));
    CHECK_EQ_U64(t, ij_ticks(LATER, LATER + 100), 3);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 2);
    CHECK_EQ_STR(t, ij_group_of(NEW_GROUP)->name, k_renamed);
    CHECK_EQ_I64(t, ij_group_of(NEW_GROUP)->order, NEW_ORDER);
    check_mirror(t, COLD_EXCHANGES + 3 + 3);
    CHECK(t, ij_quiet());
}

static void t_a_new_order_keeps_the_name_on_the_pos(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK(t, added(t));
    CHECK(t, ij_request_category_change(NEW_GROUP, POS_CATEGORY_FIELD_ORDER, OTHER_ORDER, NULL));
    CHECK_EQ_U64(t, ij_ticks(LATER, LATER + 100), 3);
    CHECK_EQ_STR(t, ij_group_of(NEW_GROUP)->name, k_new_name);
    CHECK_EQ_I64(t, ij_group_of(NEW_GROUP)->order, OTHER_ORDER);
    CHECK(t, ij_request_category_change(CHANGED_GROUP, POS_CATEGORY_FIELD_ORDER, OTHER_ORDER + 1, NULL));
    CHECK_EQ_U64(t, ij_ticks(LATER + 100, LATER + 200), 3);
    CHECK_EQ_STR(t, ij_group_of(CHANGED_GROUP)->name, "Мост");
    CHECK_EQ_I64(t, ij_group_of(CHANGED_GROUP)->order, OTHER_ORDER + 1);
    check_mirror(t, COLD_EXCHANGES + 3 + 3 + 3);
    CHECK(t, ij_quiet());
}

static bool product_into(uint32_t group) {
    pos_request_add_t request;
    memset(&request, 0, sizeof request);
    request.price_cents = NEW_PRICE;
    request.group = group;
    request.tax_group = 2;
    request.unit = 1;
    memcpy(request.name, "Нов шот", sizeof "Нов шот" - 1u);
    return ij_command(POS_REQUEST_ADD, &request, sizeof request) == HUB_OK && ij_facts_of(POS_CHANGE_SET) == 1;
}

static void t_a_product_in_a_new_category_follows_the_category(ctest_t *t) {
    uint32_t local;
    CHECK(t, cold_start());
    local = ij_request_category_add(k_new_name, POS_CATEGORY_FIELD_NAME, 0);
    CHECK(t, product_into(local));
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 4);
    CHECK(t, ij_served_before(IJ_M_GROUP_ADD, IJ_M_ADD));
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ADD], 1);
    CHECK_EQ_U64(t, ij_pos.items[IJ_ITEMS].groups[0], NEW_GROUP);
    CHECK_EQ_U64(t, ij_items_not_on_pos(), 0);
    check_mirror(t, COLD_EXCHANGES + 4);
    CHECK(t, ij_quiet());
}

static void t_a_lost_answer_to_a_category_add_does_not_add_it_twice(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK(t, pos_group_is_local(ij_request_category_add(k_new_name, POS_CATEGORY_FIELDS_ALL, NEW_ORDER)));
    ij_pos.fault = IJ_FAULT_LOST;
    ij_pos.fault_method = IJ_M_GROUP_ADD;
    ij_pos.fault_times = 1;
    CHECK_EQ_U64(t, ij_tick(AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, ij_ticks(AT + 1, AT + ICASH_RETRY_BASE_S), 0);
    CHECK_EQ_U64(t, ij_ticks(AT + ICASH_RETRY_BASE_S, LATER), 5);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 2);
    CHECK_EQ_U64(t, ij_pos.n_groups, IJ_CATEGORIES + 1);
    CHECK_EQ_U64(t, pos_category_of_key(ij_catalog(), 1), NEW_GROUP);
    check_mirror(t, COLD_EXCHANGES + 6);
    CHECK(t, ij_quiet());
}

static void t_a_rename_to_a_name_another_category_holds_never_leaves(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK(t, !ij_request_category_change(CHANGED_GROUP, POS_CATEGORY_FIELD_NAME, 0, "LANTERN"));
    CHECK_EQ_U64(t, ij_last_rejection(), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 0);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 0);
    CHECK_EQ_U64(t, ij_pos.writes, 0);
    CHECK_EQ_STR(t, ij_group_of(CHANGED_GROUP)->name, "Мост");
    CHECK_EQ_STR(t, ij_group_of(TAKEN_NAME_GROUP)->name, "Lantern");
    check_mirror(t, COLD_EXCHANGES);
    CHECK_EQ_U64(t, ij_stats.rejections, 1);
}

static void t_a_rename_and_a_delete_outside_are_picked_up_by_the_next_list(ctest_t *t) {
    pos_category_info_t info;
    CHECK(t, cold_start());
    memcpy(ij_group_of(RENAMED_GROUP)->name, "Отвън", sizeof "Отвън");
    ij_group_of(REMOVED_GROUP)->removed = true;
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 5);
    CHECK(t, core_str_eq(pos_group_name(ij_catalog(), RENAMED_GROUP), core_str_from_cstr("Отвън")));
    CHECK(t, pos_category(ij_catalog(), REMOVED_GROUP, &info));
    CHECK(t, (info.flags & POS_CATEGORY_FLAG_GONE) != 0);
    CHECK_EQ_U64(t, ij_facts_of(POS_CATEGORY_GONE), 1);
    check_mirror(t, COLD_EXCHANGES + 5);
    CHECK(t, ij_quiet());
}

static void t_a_category_with_a_remark_on_the_pos_is_never_pushed(ctest_t *t) {
    CHECK(t, cold_start());
    memcpy(ij_group_of(LOCKED_GROUP)->comment, "бележка", sizeof "бележка");
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 5);
    CHECK(t, !ij_request_category_change(LOCKED_GROUP, POS_CATEGORY_FIELD_NAME, 0, k_renamed));
    CHECK_EQ_U64(t, ij_last_rejection(), POS_REJECT_CATEGORY_LOCKED);
    CHECK_EQ_U64(t, ij_ticks(LATER, LATER + 100), 0);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 0);
    CHECK_EQ_STR(t, ij_group_of(LOCKED_GROUP)->comment, "бележка");
    check_mirror(t, COLD_EXCHANGES + 5);
    CHECK_EQ_U64(t, ij_stats.rejections, 1);
}

CTEST_SUITE("icjoint_category",
            {"a_cold_start_mirrors_twenty_categories_three_of_them_empty",
             t_a_cold_start_mirrors_twenty_categories_three_of_them_empty},
            {"a_second_pull_changes_nothing_and_appends_no_fact",
             t_a_second_pull_changes_nothing_and_appends_no_fact},
            {"a_category_added_here_reaches_the_pos_with_its_outside_id",
             t_a_category_added_here_reaches_the_pos_with_its_outside_id},
            {"a_rename_keeps_the_order_on_the_pos", t_a_rename_keeps_the_order_on_the_pos},
            {"a_new_order_keeps_the_name_on_the_pos", t_a_new_order_keeps_the_name_on_the_pos},
            {"a_product_in_a_new_category_follows_the_category",
             t_a_product_in_a_new_category_follows_the_category},
            {"a_lost_answer_to_a_category_add_does_not_add_it_twice",
             t_a_lost_answer_to_a_category_add_does_not_add_it_twice},
            {"a_rename_to_a_name_another_category_holds_never_leaves",
             t_a_rename_to_a_name_another_category_holds_never_leaves},
            {"a_rename_and_a_delete_outside_are_picked_up_by_the_next_list",
             t_a_rename_and_a_delete_outside_are_picked_up_by_the_next_list},
            {"a_category_with_a_remark_on_the_pos_is_never_pushed",
             t_a_category_with_a_remark_on_the_pos_is_never_pushed})
