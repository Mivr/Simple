#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

enum { OLD_LAST_ID = 0x074A, SEASONAL = 11, TEA = 60, BOZA = 70, OLD_ITEM = 50 };

static pos_slice_t g_catalog, g_replayed, g_zero;
static uint32_t g_keys[16];

static void put_item(uint32_t pos_id, uint32_t prev, int32_t price, uint32_t group, uint8_t status) {
    pos_put_item_t put = posfx_item(pos_id, prev, price, group);
    put.status = status;
    if (pos_id == BOZA) posfx_copy(put.inv, sizeof put.inv, "CLUB-8");
    (void)posfx_put_item(&g_catalog, &put);
}

static void pull_rest(bool with_boza) {
    put_item(OLD_ITEM, POSFX_MOJITO, 280, POSFX_SOFT, POS_STATUS_DELETED);
    (void)posfx_put_name(&g_catalog, OLD_ITEM, "Стар сок");
    if (!with_boza) {
        put_item(TEA, OLD_ITEM, 250, POSFX_HOT, POS_STATUS_NORMAL);
        (void)posfx_put_name(&g_catalog, TEA, "Чай");
        (void)posfx_pull_complete(&g_catalog, TEA, 6);
        return;
    }
    put_item(BOZA, OLD_ITEM, 350, POSFX_SOFT, POS_STATUS_NORMAL);
    (void)posfx_put_name(&g_catalog, BOZA, "Боза");
    (void)posfx_pull_complete(&g_catalog, BOZA, 6);
}

static void full_pull(void) {
    (void)posfx_put_group(&g_catalog, POSFX_COCKTAILS, "Коктейли");
    (void)posfx_put_group(&g_catalog, POSFX_HOT, "Hot drinks");
    (void)posfx_put_group(&g_catalog, POSFX_SOFT, "Безалкохолни");
    posfx_pull(&g_catalog, POSFX_GIN, 0, 650, POSFX_COCKTAILS, "Gin tonic");
    posfx_pull(&g_catalog, POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT, "Espresso");
    posfx_pull(&g_catalog, POSFX_LEMONADE, POSFX_ESPRESSO, 400, POSFX_SOFT, "Лимонада");
    posfx_pull(&g_catalog, POSFX_MOJITO, POSFX_LEMONADE, 750, POSFX_COCKTAILS, "Мохито");
    pull_rest(true);
}

static void request_changes(void) {
    pos_request_add_t ayran = posfx_add("Айрян", 300, POSFX_SOFT);
    pos_request_add_t boza = posfx_add("Боза", 350, POSFX_SOFT);
    pos_request_change_t reprice = posfx_reprice(1, 700);
    pos_request_change_t rename = posfx_rename(1, "Gin and tonic");
    pos_request_change_t espresso = posfx_reprice(2, 220);
    pos_request_change_t retire = posfx_sales(3, 1);
    (void)posfx_request_add(&g_catalog, &ayran);
    (void)posfx_request(&g_catalog, &reprice);
    (void)posfx_request(&g_catalog, &rename);
    (void)posfx_request(&g_catalog, &espresso);
    (void)posfx_refused(&g_catalog, 3, 1, "Item is locked");
    (void)posfx_request_add(&g_catalog, &boza);
    (void)posfx_done(&g_catalog, 4, 1, BOZA);
    (void)posfx_request(&g_catalog, &retire);
}

static void run_old_script(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    memset(&g_replayed, 0, sizeof g_replayed);
    posfx_log_reset();
    posfx_menu(&g_catalog);
    pull_rest(false);
    request_changes();
    full_pull();
}

static uint16_t highest_logged_type(void) {
    unsigned index;
    uint16_t highest = 0;
    for (index = 0; index < posfx_logged(); index++) {
        if (posfx_logged_type(index) > highest) highest = posfx_logged_type(index);
    }
    return highest;
}

static bool categories_untouched(const pos_slice_t *catalog) {
    return memcmp(&catalog->categories, &g_zero.categories, sizeof g_zero.categories) == 0;
}

static void t_old_commands_write_only_old_fact_ids_and_no_category_state(ctest_t *t) {
    run_old_script();
    CHECK_EQ_U64(t, posfx_logged(), 28);
    CHECK(t, highest_logged_type() <= OLD_LAST_ID);
    CHECK_EQ_U64(t, highest_logged_type(), POS_REJECTED - 1u);
    CHECK(t, categories_untouched(&g_catalog));
    full_pull();
    CHECK_EQ_U64(t, posfx_logged(), 28);
    posfx_replay(&g_replayed);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_catalog, sizeof g_catalog);
    CHECK_EQ_U64(t, sizeof g_replayed, 117296);
}

static bool view_is(uint32_t key, int32_t price, uint8_t sale, uint8_t sync, const char *name) {
    pos_view_t view = posfx_view(&g_replayed, key);
    return view.price_cents == price && view.sale == sale && view.sync == sync && posfx_is(view.name, name);
}

static void t_the_old_script_replays_into_the_views_it_had(ctest_t *t) {
    run_old_script();
    posfx_replay(&g_replayed);
    CHECK(t, view_is(1, 700, POS_SALE_ON, POS_SYNC_WAITING, "Gin and tonic"));
    CHECK(t, view_is(2, 200, POS_SALE_ON, POS_SYNC_FAILED, "Espresso"));
    CHECK(t, posfx_is(posfx_view(&g_replayed, 2).reason, "Item is locked"));
    CHECK(t, view_is(3, 400, POS_SALE_RETIRED, POS_SYNC_WAITING, "Лимонада"));
    CHECK(t, view_is(4, 750, POS_SALE_ON, POS_SYNC_ON_POS, "Мохито"));
    CHECK(t, view_is(5, 280, POS_SALE_DELETED, POS_SYNC_NONE, "Стар сок"));
    CHECK(t, view_is(6, 250, POS_SALE_GONE, POS_SYNC_NONE, "Чай"));
    CHECK(t, view_is(7, 300, POS_SALE_ON, POS_SYNC_WAITING, "Айрян"));
    CHECK(t, posfx_inv_is(&g_replayed, 7, "CLUB-7"));
    CHECK(t, view_is(8, 350, POS_SALE_ON, POS_SYNC_ON_POS, "Боза"));
    CHECK_EQ_U64(t, posfx_last(&g_replayed, 8), POS_LAST_APPLIED);
    CHECK_EQ_U64(t, posfx_key(&g_replayed, BOZA), 8);
    CHECK(t, pos_menu_read(&g_replayed));
}

static void check_list(ctest_t *t, const pos_slice_t *catalog, const uint32_t *expected, size_t count) {
    size_t index, listed = pos_list(catalog, NULL, g_keys, 16);
    CHECK_EQ_U64(t, listed, count);
    for (index = 0; index < count && index < listed; index++) CHECK_EQ_U64(t, g_keys[index], expected[index]);
}

static void check_group(ctest_t *t, const pos_slice_t *catalog, uint32_t group, uint32_t on_sale, uint32_t retired) {
    pos_group_info_t info;
    CHECK(t, pos_group_info(catalog, group, &info));
    CHECK_EQ_U64(t, info.on_sale, on_sale);
    CHECK_EQ_U64(t, info.retired, retired);
    CHECK_EQ_U64(t, info.tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, info.unit, POSFX_UNIT);
    CHECK_EQ_U64(t, info.flags, 0);
}

static void t_the_old_script_replays_into_the_lists_groups_and_counts_it_had(ctest_t *t) {
    static const uint32_t on_sale[] = {2, 7, 8, 1, 4};
    static const uint32_t groups[] = {POSFX_HOT, POSFX_SOFT, POSFX_COCKTAILS};
    uint32_t waiting = 0, failed = 0, changes[8];
    size_t index;
    run_old_script();
    posfx_replay(&g_replayed);
    check_list(t, &g_replayed, on_sale, 5);
    CHECK_EQ_U64(t, pos_group_list(&g_replayed, g_keys, 16), 3);
    for (index = 0; index < 3; index++) CHECK_EQ_U64(t, g_keys[index], groups[index]);
    check_group(t, &g_replayed, POSFX_COCKTAILS, 2, 0);
    check_group(t, &g_replayed, POSFX_HOT, 1, 0);
    check_group(t, &g_replayed, POSFX_SOFT, 2, 1);
    CHECK(t, posfx_is(pos_group_name(&g_replayed, POSFX_SOFT), "Безалкохолни"));
    CHECK_EQ_U64(t, pos_group_by_name(&g_replayed, core_str_from_cstr("hot DRINKS")), POSFX_HOT);
    pos_change_counts(&g_replayed, &waiting, &failed);
    CHECK_EQ_U64(t, waiting, 3);
    CHECK_EQ_U64(t, failed, 1);
    CHECK_EQ_U64(t, pos_next_waiting(&g_replayed, 0), 1);
    CHECK_EQ_U64(t, pos_changes(&g_replayed, changes, 8), 4);
    CHECK_EQ_U64(t, changes[3], 5);
}

static void check_learned(ctest_t *t, uint32_t group, uint32_t on_sale, uint32_t retired, uint32_t deleted) {
    pos_category_info_t info = catfx_info(&g_replayed, group);
    CHECK_EQ_U64(t, info.group, group);
    CHECK_EQ_U64(t, info.key + info.flags + info.change + info.rev + info.kind + info.state + info.mask, 0);
    CHECK_EQ_U64(t, info.sync, POS_SYNC_NONE);
    CHECK(t, !info.order_known);
    CHECK_EQ_U64(t, info.stand + info.stand_name.len + info.reason.len, 0);
    CHECK_EQ_U64(t, info.on_sale, on_sale);
    CHECK_EQ_U64(t, info.retired, retired);
    CHECK_EQ_U64(t, info.deleted, deleted);
    CHECK(t, !info.empty);
    CHECK(t, core_str_eq(info.name, pos_group_name(&g_replayed, group)));
}

static void t_groups_of_the_old_log_are_categories_learned_from_items(ctest_t *t) {
    uint32_t waiting = 9, failed = 9;
    run_old_script();
    posfx_replay(&g_replayed);
    check_learned(t, POSFX_COCKTAILS, 2, 0, 0);
    check_learned(t, POSFX_HOT, 1, 0, 0);
    check_learned(t, POSFX_SOFT, 2, 1, 1);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_replayed, 0), 0);
    pos_category_change_counts(&g_replayed, &waiting, &failed);
    CHECK_EQ_U64(t, waiting + failed, 0);
    CHECK_EQ_U64(t, pos_category_of_key(&g_replayed, 1), 0);
}

static unsigned first_group_list(void) {
    unsigned before = posfx_logged();
    (void)catfx_list_row(&g_catalog, POSFX_COCKTAILS, 0, CATFX_ORDER_COCKTAILS, "Коктейли");
    (void)catfx_list_row(&g_catalog, POSFX_HOT, POSFX_COCKTAILS, CATFX_ORDER_HOT, "Hot drinks");
    (void)catfx_list_row(&g_catalog, POSFX_SOFT, POSFX_HOT, CATFX_ORDER_SOFT, "Безалкохолни");
    (void)catfx_list_row(&g_catalog, SEASONAL, POSFX_SOFT, 0, "Сезонни");
    (void)catfx_complete(&g_catalog, SEASONAL, 4);
    return posfx_logged() - before;
}

static unsigned logged_since(unsigned from, uint16_t type) {
    unsigned index, count = 0;
    for (index = from; index < posfx_logged(); index++) count += posfx_logged_type(index) == type ? 1u : 0u;
    return count;
}

static void t_the_first_group_list_after_deployment_adds_only_the_listing(ctest_t *t) {
    static const uint32_t on_sale[] = {2, 7, 8, 1, 4};
    unsigned before;
    run_old_script();
    before = posfx_logged();
    CHECK_EQ_U64(t, first_group_list(), 5);
    CHECK_EQ_U64(t, logged_since(before, POS_CATEGORY_SET), 4);
    CHECK_EQ_U64(t, logged_since(before, POS_GROUP_SET), 1);
    CHECK_EQ_U64(t, first_group_list(), 0);
    full_pull();
    CHECK_EQ_U64(t, posfx_logged(), before + 5u);
    check_list(t, &g_catalog, on_sale, 5);
    CHECK(t, catfx_info(&g_catalog, SEASONAL).empty);
    CHECK_EQ_U64(t, catfx_sync(&g_catalog, POSFX_SOFT), POS_SYNC_ON_POS);
    CHECK_EQ_I64(t, catfx_order(&g_catalog, POSFX_SOFT), CATFX_ORDER_SOFT);
    posfx_replay(&g_replayed);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_catalog, sizeof g_catalog);
}

static void fold_fact(uint16_t type, const void *payload) {
    ev_t fact = posfx_ev(type, payload, pos_type(type)->payload);
    pos_fold(&g_replayed, &fact);
}

static void fold_item(uint32_t key, uint32_t pos_id, int32_t price, uint32_t group, const char *name) {
    pos_put_item_t put = posfx_item(pos_id, 0, price, group);
    pos_item_set_t set;
    pos_item_named_t named;
    memcpy(&set, &put, sizeof set);
    set.key = key;
    set.pos_id = pos_id;
    set.forbid = key == 4 ? 1 : 0;
    fold_fact(POS_ITEM_SET, &set);
    memset(&named, 0, sizeof named);
    named.key = key;
    posfx_copy(named.name, sizeof named.name, name);
    fold_fact(POS_ITEM_NAMED, &named);
}

static void fold_group(uint32_t group, const char *name) {
    pos_group_t set;
    memset(&set, 0, sizeof set);
    set.group = group;
    posfx_copy(set.name, sizeof set.name, name);
    fold_fact(POS_GROUP_SET, &set);
}

static void fold_change(uint32_t change, uint32_t key, int32_t price, uint8_t kind, uint8_t mask) {
    pos_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.key = key;
    set.price_cents = price;
    set.kind = kind;
    set.mask = mask;
    if (kind == POS_CHANGE_ADD) {
        set.group = POSFX_SOFT;
        set.tax_group = POSFX_TAX;
        set.unit = POSFX_UNIT;
    }
    fold_fact(POS_CHANGE_SET, &set);
}

static void fold_change_name(uint32_t change, const char *name) {
    pos_change_named_t named;
    memset(&named, 0, sizeof named);
    named.change = change;
    posfx_copy(named.name, sizeof named.name, name);
    fold_fact(POS_CHANGE_NAMED, &named);
}

static void fold_outcomes(void) {
    pos_failure_t failed = {3, 1, "Item is locked"};
    pos_change_applied_t applied = {4, 1, 3, POSFX_LEMONADE, POS_APPLIED_DONE, {0}};
    pos_key_t gone = {6, 0};
    pos_rejected_t rejected = {POS_REQUEST_CHANGE, POS_REJECT_UNKNOWN_ITEM, 0, 99, 0, 0, 0, 0};
    fold_fact(POS_CHANGE_FAILED, &failed);
    fold_fact(POS_CHANGE_APPLIED, &applied);
    fold_fact(POS_ITEM_GONE, &gone);
    fold_fact(POS_REJECTED, &rejected);
}

static void fold_current_log(void) {
    memset(&g_replayed, 0, sizeof g_replayed);
    fold_group(POSFX_COCKTAILS, "Коктейли");
    fold_group(POSFX_HOT, "Hot drinks");
    fold_group(POSFX_SOFT, "Безалкохолни");
    fold_item(1, POSFX_GIN, 650, POSFX_COCKTAILS, "Gin tonic");
    fold_item(2, POSFX_ESPRESSO, 200, POSFX_HOT, "Espresso");
    fold_item(3, POSFX_LEMONADE, 400, POSFX_SOFT, "Лимонада");
    fold_item(4, POSFX_MOJITO, 750, POSFX_COCKTAILS, "Мохито");
    fold_item(6, TEA, 250, POSFX_HOT, "Чай");
    fold_change(1, 1, 700, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    fold_change(2, 5, 300, POS_CHANGE_ADD, POS_FIELDS_ALL);
    fold_change_name(2, "Айрян");
    fold_change(3, 2, 220, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    fold_change(4, 3, 0, POS_CHANGE_UPDATE, POS_FIELD_NAME);
    fold_change_name(4, "Домашна лимонада");
    fold_outcomes();
}

static void t_a_log_of_current_facts_keeps_its_views_and_counts(ctest_t *t) {
    static const uint32_t on_sale[] = {2, 5, 3, 1};
    uint32_t waiting = 0, failed = 0;
    fold_current_log();
    CHECK(t, categories_untouched(&g_replayed));
    check_list(t, &g_replayed, on_sale, 4);
    CHECK(t, view_is(1, 700, POS_SALE_ON, POS_SYNC_WAITING, "Gin tonic"));
    CHECK(t, view_is(2, 200, POS_SALE_ON, POS_SYNC_FAILED, "Espresso"));
    CHECK(t, view_is(3, 400, POS_SALE_ON, POS_SYNC_ON_POS, "Домашна лимонада"));
    CHECK_EQ_U64(t, posfx_last(&g_replayed, 3), POS_LAST_APPLIED);
    CHECK(t, view_is(4, 750, POS_SALE_RETIRED, POS_SYNC_ON_POS, "Мохито"));
    CHECK(t, view_is(5, 300, POS_SALE_ON, POS_SYNC_WAITING, "Айрян"));
    CHECK(t, view_is(6, 250, POS_SALE_GONE, POS_SYNC_NONE, "Чай"));
    check_group(t, &g_replayed, POSFX_COCKTAILS, 1, 1);
    check_group(t, &g_replayed, POSFX_HOT, 1, 0);
    check_group(t, &g_replayed, POSFX_SOFT, 2, 0);
    pos_change_counts(&g_replayed, &waiting, &failed);
    CHECK_EQ_U64(t, waiting, 2);
    CHECK_EQ_U64(t, failed, 1);
    CHECK_EQ_U64(t, pos_next_waiting(&g_replayed, 0), 1);
    CHECK_EQ_U64(t, g_replayed.n_rejected, 1);
    CHECK_EQ_U64(t, g_replayed.n_unapplied, 0);
}

static void t_a_log_of_current_facts_shows_its_groups_as_learned_categories(ctest_t *t) {
    fold_current_log();
    check_learned(t, POSFX_COCKTAILS, 1, 1, 0);
    check_learned(t, POSFX_HOT, 1, 0, 0);
    check_learned(t, POSFX_SOFT, 2, 0, 0);
    CHECK_EQ_U64(t, pos_group_list(&g_replayed, g_keys, 16), 3);
    CHECK_EQ_U64(t, g_keys[0], POSFX_HOT);
    CHECK_EQ_U64(t, g_keys[2], POSFX_COCKTAILS);
    CHECK_EQ_U64(t, pos_category_next_waiting(&g_replayed, 0), 0);
}

CTEST_SUITE("catalog_compat",
    {"old_commands_write_only_old_fact_ids_and_no_category_state",
     t_old_commands_write_only_old_fact_ids_and_no_category_state},
    {"the_old_script_replays_into_the_views_it_had", t_the_old_script_replays_into_the_views_it_had},
    {"the_old_script_replays_into_the_lists_groups_and_counts_it_had",
     t_the_old_script_replays_into_the_lists_groups_and_counts_it_had},
    {"groups_of_the_old_log_are_categories_learned_from_items",
     t_groups_of_the_old_log_are_categories_learned_from_items},
    {"the_first_group_list_after_deployment_adds_only_the_listing",
     t_the_first_group_list_after_deployment_adds_only_the_listing},
    {"a_log_of_current_facts_keeps_its_views_and_counts", t_a_log_of_current_facts_keeps_its_views_and_counts},
    {"a_log_of_current_facts_shows_its_groups_as_learned_categories",
     t_a_log_of_current_facts_shows_its_groups_as_learned_categories})
