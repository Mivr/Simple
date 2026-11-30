#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog;
static uint32_t g_groups[POS_GROUPS_CAP];

static void listed(void) {
    catfx_listed_menu(&g_catalog);
}

static unsigned request(const pos_request_category_change_t *change) {
    return catfx_change(&g_catalog, change);
}

static void fold_fact(uint16_t type, const void *payload) {
    ev_t fact = posfx_ev(type, payload, pos_type(type)->payload);
    pos_fold(&g_catalog, &fact);
}

static void put_cut_name(uint32_t group, const char *name) {
    pos_group_t put;
    ev_t command;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.flags = POS_FLAG_NAME_CUT;
    posfx_copy(put.name, sizeof put.name, name);
    command = posfx_ev(POS_PUT_CATEGORY_NAME, &put, sizeof put);
    (void)posfx_send(&g_catalog, &command);
}

static void t_a_waiting_change_overlays_name_and_order(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли");
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 12);
    pos_group_info_t info;
    listed();
    put_cut_name(POSFX_HOT, "Hot drinks and every tea");
    CHECK_EQ_U64(t, catfx_name_flags(&g_catalog, POSFX_HOT), POS_FLAG_NAME_CUT);
    CHECK_EQ_U64(t, request(&rename), 1);
    CHECK_EQ_U64(t, request(&reorder), 1);
    CHECK(t, catfx_named(&g_catalog, POSFX_HOT, "Топли"));
    CHECK_EQ_U64(t, catfx_name_flags(&g_catalog, POSFX_HOT), 0);
    CHECK_EQ_I64(t, catfx_order(&g_catalog, POSFX_HOT), 12);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Топли"));
    CHECK(t, pos_group_info(&g_catalog, POSFX_HOT, &info));
    CHECK(t, posfx_is(info.name, "Топли"));
    CHECK_EQ_U64(t, info.flags, 0);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("топли")), POSFX_HOT);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("Hot drinks and every tea")), 0);
}

static void t_a_failed_update_is_not_overlaid_but_a_local_failed_add_is(ctest_t *t) {
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли");
    listed();
    (void)request(&rename);
    (void)catfx_refused(&g_catalog, 1, 1, "Locked");
    CHECK(t, catfx_named(&g_catalog, POSFX_HOT, "Hot drinks"));
    CHECK_EQ_I64(t, catfx_order(&g_catalog, POSFX_HOT), CATFX_ORDER_HOT);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_HOT), POS_SYNC_FAILED);
    CHECK(t, posfx_is(catfx_info(&g_catalog, POSFX_HOT).reason, "Locked"));
    (void)catfx_add_ordered(&g_catalog, "Ядки", 5);
    (void)catfx_refused(&g_catalog, 2, 1, "Server error");
    CHECK(t, catfx_named(&g_catalog, CATFX_FIRST_LOCAL, "Ядки"));
    CHECK_EQ_I64(t, catfx_order(&g_catalog, CATFX_FIRST_LOCAL), 5);
    CHECK(t, catfx_order_known(&g_catalog, CATFX_FIRST_LOCAL));
}

static void t_order_and_stand_are_known_only_from_the_list(ctest_t *t) {
    pos_put_category_t put = catfx_listing(POSFX_COCKTAILS, 0, 4);
    pos_category_info_t info;
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
    info = catfx_info(&g_catalog, POSFX_COCKTAILS);
    CHECK(t, !info.order_known);
    CHECK_EQ_U64(t, info.sync, POS_SYNC_NONE);
    CHECK_EQ_U64(t, info.stand_name.len, 0);
    put.stand = CATFX_STAND;
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    posfx_copy(put.stand_name, sizeof put.stand_name, "Бар 1");
    (void)catfx_put_category(&g_catalog, &put);
    info = catfx_info(&g_catalog, POSFX_COCKTAILS);
    CHECK(t, info.order_known);
    CHECK_EQ_I64(t, info.order, 4);
    CHECK_EQ_U64(t, info.stand, CATFX_STAND);
    CHECK(t, posfx_is(info.stand_name, "Бар 1"));
    CHECK_EQ_U64(t, info.sync, POS_SYNC_ON_POS);
    (void)catfx_add(&g_catalog, "Ядки");
    CHECK(t, catfx_order_known(&g_catalog, CATFX_FIRST_LOCAL));
    CHECK_EQ_I64(t, catfx_order(&g_catalog, CATFX_FIRST_LOCAL), 0);
}

static void add_deleted_and_retired_items(void) {
    pos_put_item_t deleted = posfx_item(50, 50, 300, POSFX_SOFT);
    pos_put_item_t retired = posfx_item(51, 51, 300, POSFX_SOFT);
    deleted.status = POS_STATUS_DELETED;
    retired.forbid = 1;
    (void)posfx_put_item(&g_catalog, &deleted);
    (void)posfx_put_item(&g_catalog, &retired);
}

static void t_counts_split_by_sale_and_skip_gone_items(ctest_t *t) {
    pos_category_info_t info;
    listed();
    add_deleted_and_retired_items();
    (void)catfx_put_name(&g_catalog, CATFX_SNACKS, "Ядки");
    info = catfx_info(&g_catalog, POSFX_SOFT);
    CHECK_EQ_U64(t, info.on_sale, 1);
    CHECK_EQ_U64(t, info.retired, 1);
    CHECK_EQ_U64(t, info.deleted, 1);
    CHECK(t, !info.empty);
    CHECK_EQ_U64(t, info.tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, info.unit, POSFX_UNIT);
    CHECK(t, catfx_info(&g_catalog, CATFX_SNACKS).empty);
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, POSFX_ESPRESSO, 3), 4);
    info = catfx_info(&g_catalog, POSFX_COCKTAILS);
    CHECK_EQ_U64(t, info.on_sale, 1);
    info = catfx_info(&g_catalog, POSFX_SOFT);
    CHECK_EQ_U64(t, info.on_sale + info.retired + info.deleted, 0);
    CHECK(t, info.empty);
}

static void t_a_local_category_has_no_defaults_and_counts_waiting_products(ctest_t *t) {
    pos_request_add_t add = posfx_add("Бадеми", 450, CATFX_FIRST_LOCAL);
    pos_category_info_t info;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    add.tax_group = POSFX_TAX;
    add.unit = POSFX_UNIT;
    (void)posfx_request_add(&g_catalog, &add);
    info = catfx_info(&g_catalog, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, info.on_sale, 1);
    CHECK(t, !info.empty);
    CHECK_EQ_U64(t, info.tax_group, 0);
    CHECK_EQ_U64(t, info.unit, 0);
    CHECK_EQ_U64(t, info.change, 1);
    CHECK_EQ_U64(t, info.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, info.mask, POS_CATEGORY_FIELD_NAME);
}

static void t_push_of_an_add_sends_the_name_and_the_order_only_when_given(ctest_t *t) {
    pos_category_push_t push;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    (void)catfx_add_ordered(&g_catalog, "Сирена", 0);
    push = catfx_push(&g_catalog, 1);
    CHECK_EQ_U64(t, push.group, 0);
    CHECK_EQ_U64(t, push.kind, POS_CHANGE_ADD);
    CHECK(t, posfx_is(push.name, "Ядки"));
    CHECK(t, !push.send_order);
    CHECK(t, push.pushable);
    push = catfx_push(&g_catalog, 2);
    CHECK(t, push.send_order);
    CHECK_EQ_I64(t, push.order, 0);
    CHECK_EQ_U64(t, push.rev, 1);
    CHECK_EQ_U64(t, push.state, POS_STATE_WAITING);
}

static void t_push_of_an_update_sends_back_every_value(ctest_t *t) {
    pos_put_category_t put = catfx_listing(POSFX_HOT, POSFX_COCKTAILS, -4);
    pos_request_category_change_t rename = catfx_rename(POSFX_HOT, "Топли");
    pos_request_category_change_t reorder = catfx_reorder(POSFX_SOFT, 2);
    pos_category_push_t push;
    listed();
    (void)catfx_put_category(&g_catalog, &put);
    (void)request(&rename);
    (void)request(&reorder);
    push = catfx_push(&g_catalog, 1);
    CHECK_EQ_U64(t, push.group, POSFX_HOT);
    CHECK(t, posfx_is(push.name, "Топли"));
    CHECK_EQ_I64(t, push.order, -4);
    CHECK(t, push.send_order);
    CHECK(t, push.pushable);
    push = catfx_push(&g_catalog, 2);
    CHECK(t, posfx_is(push.name, "Безалкохолни"));
    CHECK_EQ_I64(t, push.order, 2);
    CHECK_EQ_U64(t, push.mask, POS_CATEGORY_FIELD_ORDER);
}

static void t_an_update_is_pushable_only_when_listed_unlocked_and_whole(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 2);
    pos_category_set_t locked = {POSFX_HOT, 7, 0, POS_CATEGORY_FLAG_EXTRAS, {0}, {0}};
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
    (void)request(&reorder);
    CHECK(t, !catfx_pushable(&g_catalog, 1));
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 0);
    (void)catfx_list_menu(&g_catalog);
    CHECK(t, catfx_pushable(&g_catalog, 1));
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 1);
    fold_fact(POS_CATEGORY_SET, &locked);
    CHECK(t, !catfx_pushable(&g_catalog, 1));
    locked.flags = 0;
    fold_fact(POS_CATEGORY_SET, &locked);
    put_cut_name(POSFX_HOT, "Hot drinks and every tea");
    CHECK(t, !catfx_pushable(&g_catalog, 1));
    (void)catfx_refused(&g_catalog, 1, 1, "x");
    CHECK(t, !catfx_pushable(&g_catalog, 1));
    CHECK_EQ_U64(t, catfx_push(&g_catalog, 1).state, POS_STATE_FAILED);
}

static void t_next_waiting_skips_unpushable_changes_and_starts_after(ctest_t *t) {
    pos_request_category_change_t reorder = catfx_reorder(POSFX_HOT, 2);
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
    (void)request(&reorder);
    (void)catfx_add(&g_catalog, "Ядки");
    (void)catfx_add(&g_catalog, "Сирена");
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 2);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 2), 3);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 3), 0);
    (void)catfx_refused(&g_catalog, 2, 1, "x");
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 3);
}

static void t_change_counts_cover_waiting_and_failed_category_changes(ctest_t *t) {
    uint32_t waiting = 9, failed = 9;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    (void)catfx_add(&g_catalog, "Сирена");
    (void)catfx_refused(&g_catalog, 1, 1, "x");
    pos_category_change_counts(&g_catalog, &waiting, &failed);
    CHECK_EQ_U64(t, waiting, 1);
    CHECK_EQ_U64(t, failed, 1);
    pos_change_counts(&g_catalog, &waiting, &failed);
    CHECK_EQ_U64(t, waiting, 0);
    CHECK_EQ_U64(t, failed, 0);
    pos_category_change_counts(NULL, &waiting, &failed);
    CHECK_EQ_U64(t, waiting + failed, 0);
    pos_category_change_counts(&g_catalog, NULL, NULL);
}

static void t_product_pushes_wait_for_their_local_category(ctest_t *t) {
    pos_request_change_t regroup = posfx_regroup(2, CATFX_FIRST_LOCAL);
    pos_request_change_t reprice = posfx_reprice(1, 700);
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    (void)posfx_request(&g_catalog, &regroup);
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 2);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 1);
    (void)catfx_done(&g_catalog, 1, 1, CATFX_NEW_ID);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 1);
    CHECK_EQ_U64(t, posfx_change(&g_catalog, 2).group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_catalog, 0), 0);
}

static void t_group_by_name_skips_gone_and_list_holds_every_slot(ctest_t *t) {
    size_t count;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    (void)catfx_add(&g_catalog, "Аперитиви");
    (void)catfx_complete(&g_catalog, POSFX_HOT, 2);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("безалкохолни")), 0);
    CHECK_EQ_U64(t, pos_group_by_name(&g_catalog, core_str_from_cstr("ядки")), CATFX_FIRST_LOCAL);
    count = pos_group_list(&g_catalog, g_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(t, count, 5);
    CHECK_EQ_U64(t, g_groups[0], POSFX_HOT);
    CHECK_EQ_U64(t, g_groups[1], CATFX_SECOND_LOCAL);
    CHECK_EQ_U64(t, g_groups[2], POSFX_SOFT);
    CHECK_EQ_U64(t, g_groups[3], POSFX_COCKTAILS);
    CHECK_EQ_U64(t, g_groups[4], CATFX_FIRST_LOCAL);
}

static void t_category_selectors_refuse_null_and_zero_inputs(ctest_t *t) {
    pos_category_info_t info;
    pos_category_push_t push;
    listed();
    (void)catfx_add(&g_catalog, "Ядки");
    CHECK(t, !pos_category(NULL, POSFX_HOT, &info));
    CHECK(t, !pos_category(&g_catalog, 0, &info));
    CHECK(t, !pos_category(&g_catalog, POSFX_HOT, NULL));
    CHECK(t, !pos_category(&g_catalog, CATFX_SNACKS, &info));
    CHECK_EQ_U64(t, pos_category_of_key(NULL, 1), 0);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 0), 0);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), CATFX_FIRST_LOCAL);
    CHECK(t, !pos_category_push(NULL, 1, &push));
    CHECK(t, !pos_category_push(&g_catalog, 0, &push));
    CHECK(t, !pos_category_push(&g_catalog, 1, NULL));
    CHECK(t, !pos_category_push(&g_catalog, 2, &push));
    CHECK_EQ_U64(t, pos_category_next_waiting(NULL, 0), 0);
    CHECK(t, pos_group_is_local(POS_GROUP_LOCAL));
    CHECK(t, pos_group_is_local(UINT32_MAX));
    CHECK(t, !pos_group_is_local(0x7FFFFFFFu));
}

CTEST_SUITE("catalog_category_view",
    {"a_waiting_change_overlays_name_and_order", t_a_waiting_change_overlays_name_and_order},
    {"a_failed_update_is_not_overlaid_but_a_local_failed_add_is",
     t_a_failed_update_is_not_overlaid_but_a_local_failed_add_is},
    {"order_and_stand_are_known_only_from_the_list", t_order_and_stand_are_known_only_from_the_list},
    {"counts_split_by_sale_and_skip_gone_items", t_counts_split_by_sale_and_skip_gone_items},
    {"a_local_category_has_no_defaults_and_counts_waiting_products",
     t_a_local_category_has_no_defaults_and_counts_waiting_products},
    {"push_of_an_add_sends_the_name_and_the_order_only_when_given",
     t_push_of_an_add_sends_the_name_and_the_order_only_when_given},
    {"push_of_an_update_sends_back_every_value", t_push_of_an_update_sends_back_every_value},
    {"an_update_is_pushable_only_when_listed_unlocked_and_whole",
     t_an_update_is_pushable_only_when_listed_unlocked_and_whole},
    {"next_waiting_skips_unpushable_changes_and_starts_after",
     t_next_waiting_skips_unpushable_changes_and_starts_after},
    {"change_counts_cover_waiting_and_failed_category_changes",
     t_change_counts_cover_waiting_and_failed_category_changes},
    {"product_pushes_wait_for_their_local_category", t_product_pushes_wait_for_their_local_category},
    {"group_by_name_skips_gone_and_list_holds_every_slot", t_group_by_name_skips_gone_and_list_holds_every_slot},
    {"category_selectors_refuse_null_and_zero_inputs", t_category_selectors_refuse_null_and_zero_inputs})
