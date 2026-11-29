#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog, g_replayed;

static void start(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    memset(&g_replayed, 0, sizeof g_replayed);
    posfx_log_reset();
    posfx_menu(&g_catalog);
}

static unsigned pull_menu(int32_t gin_price, const char *espresso_name) {
    unsigned before = posfx_logged();
    (void)posfx_put_group(&g_catalog, POSFX_COCKTAILS, "Коктейли");
    (void)posfx_put_group(&g_catalog, POSFX_HOT, "Hot drinks");
    (void)posfx_put_group(&g_catalog, POSFX_SOFT, "Безалкохолни");
    posfx_pull(&g_catalog, POSFX_GIN, 0, gin_price, POSFX_COCKTAILS, "Gin tonic");
    posfx_pull(&g_catalog, POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT, espresso_name);
    posfx_pull(&g_catalog, POSFX_LEMONADE, POSFX_ESPRESSO, 400, POSFX_SOFT, "Лимонада");
    posfx_pull(&g_catalog, POSFX_MOJITO, POSFX_LEMONADE, 750, POSFX_COCKTAILS, "Мохито");
    (void)posfx_pull_complete(&g_catalog, POSFX_MOJITO, 4);
    return posfx_logged() - before;
}

static void t_the_same_pull_twice_appends_nothing(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, posfx_logged(), 11);
    CHECK_EQ_U64(t, pull_menu(650, "Espresso"), 0);
    CHECK_EQ_U64(t, g_catalog.n_items, 4);
    CHECK_EQ_U64(t, g_catalog.n_groups, 3);
}

static void t_a_pull_while_a_change_waits_keeps_the_requested_value(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(1, 700);
    start();
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, pull_menu(650, "Espresso"), 0);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 1), 700);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 1), POS_SYNC_WAITING);
    CHECK_EQ_U64(t, pull_menu(680, "Espresso"), 1);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 1), 700);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 1), POS_LAST_NONE);
    CHECK_EQ_I64(t, g_catalog.items[0].price_cents, 680);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 1);
}

static void t_an_applied_change_is_confirmed_by_the_next_pull(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(1, 700);
    start();
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, pull_menu(680, "Espresso"), 1);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 1), 700);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 1), POS_LAST_APPLIED);
    CHECK_EQ_U64(t, pull_menu(700, "Espresso"), 0);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 1), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 1), POS_LAST_APPLIED);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 0);
}

static void t_a_failed_change_edited_and_requested_again_reaches_the_pos(ctest_t *t) {
    pos_request_change_t rename = posfx_rename(2, "Еспресо двойно голямо");
    start();
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &rename), 2);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 1, "Name is too long"), 1);
    CHECK(t, posfx_named(&g_catalog, 2, "Espresso"));
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 2), POS_SYNC_FAILED);
    rename = posfx_rename(2, "Еспресо");
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &rename), 2);
    CHECK_EQ_U64(t, posfx_change_rev(&g_catalog, 2), 2);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 2), POS_SYNC_WAITING);
    CHECK(t, posfx_named(&g_catalog, 2, "Еспресо"));
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 1, "Name is too long"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 2, 0), 1);
    CHECK_EQ_U64(t, pull_menu(650, "Еспресо"), 0);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 2), POS_SYNC_ON_POS);
}

static void t_an_add_bound_by_a_pull_is_then_applied_without_a_duplicate(ctest_t *t) {
    pos_request_add_t add = posfx_add("Айрян", 300, POSFX_SOFT);
    pos_put_item_t put = posfx_item(60, POSFX_MOJITO, 300, POSFX_SOFT);
    start();
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 1);
    posfx_copy(put.inv, sizeof put.inv, "CLUB-5");
    CHECK_EQ_U64(t, pull_menu(650, "Espresso"), 0);
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 2);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, 60, "Айрян"), 1);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 5), POS_LAST_NONE);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 5), POS_SYNC_WAITING);
    CHECK_EQ_U64(t, posfx_change_kind(&g_catalog, 5), POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 60), 1);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 5), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 5), POS_LAST_APPLIED);
    CHECK_EQ_U64(t, posfx_key(&g_catalog, 60), 5);
    CHECK_EQ_U64(t, g_catalog.n_items, 5);
    CHECK(t, posfx_inv_is(&g_catalog, 5, "CLUB-5"));
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 0);
}

static void t_an_edit_made_on_the_pos_is_taken_and_recorded(ctest_t *t) {
    pos_put_item_t put = posfx_item(POSFX_LEMONADE, POSFX_ESPRESSO, 450, POSFX_SOFT);
    pos_change_info_t info;
    start();
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &put), 1);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, POSFX_LEMONADE, "Лимонада домашна"), 1);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 3), 450);
    CHECK(t, posfx_named(&g_catalog, 3, "Лимонада домашна"));
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 3), POS_LAST_OUTSIDE);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 3), POS_SYNC_ON_POS);
    CHECK(t, !pos_change_of(&g_catalog, 3, &info));
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
}

static void t_an_item_gone_while_its_change_waits_ends_the_change(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(4, 800);
    pos_change_info_t info;
    start();
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_pull_complete(&g_catalog, POSFX_LEMONADE, 3), 1);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 4), POS_SALE_GONE);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 4), POS_SYNC_NONE);
    CHECK(t, !pos_change_of(&g_catalog, 4, &info));
    CHECK_EQ_U64(t, pos_next_waiting(&g_catalog, 0), 0);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_NOT_ON_POS);
    CHECK_EQ_U64(t, pull_menu(650, "Espresso"), 1);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 4), POS_SALE_ON);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 4), 750);
}

static void run_scripted_session(void) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_request_change_t rename = posfx_rename(2, "Еспресо");
    pos_request_change_t retire = posfx_sales(5, 1);
    pos_request_change_t bad = posfx_reprice(99, 1);
    (void)posfx_request_add(&g_catalog, &add);
    (void)posfx_request(&g_catalog, &reprice);
    (void)posfx_request(&g_catalog, &rename);
    (void)posfx_done(&g_catalog, 2, 1, 0);
    (void)posfx_done(&g_catalog, 2, 2, 0);
    (void)posfx_refused(&g_catalog, 1, 1, "Duplicate number");
    (void)posfx_request(&g_catalog, &retire);
    (void)posfx_request(&g_catalog, &bad);
    (void)pull_menu(660, "Еспресо");
}

static void t_replaying_the_facts_of_a_session_rebuilds_the_same_slice(ctest_t *t) {
    start();
    run_scripted_session();
    CHECK_EQ_U64(t, g_catalog.n_items, 4);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.n_rejected, 1);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 1), POS_LAST_OUTSIDE);
    CHECK(t, posfx_named(&g_catalog, 2, "Еспресо"));
    posfx_replay(&g_replayed);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_catalog, sizeof g_catalog);
}

CTEST_SUITE("catalog_scenario",
    {"the_same_pull_twice_appends_nothing", t_the_same_pull_twice_appends_nothing},
    {"a_pull_while_a_change_waits_keeps_the_requested_value", t_a_pull_while_a_change_waits_keeps_the_requested_value},
    {"an_applied_change_is_confirmed_by_the_next_pull", t_an_applied_change_is_confirmed_by_the_next_pull},
    {"a_failed_change_edited_and_requested_again_reaches_the_pos",
     t_a_failed_change_edited_and_requested_again_reaches_the_pos},
    {"an_add_bound_by_a_pull_is_then_applied_without_a_duplicate",
     t_an_add_bound_by_a_pull_is_then_applied_without_a_duplicate},
    {"an_edit_made_on_the_pos_is_taken_and_recorded", t_an_edit_made_on_the_pos_is_taken_and_recorded},
    {"an_item_gone_while_its_change_waits_ends_the_change", t_an_item_gone_while_its_change_waits_ends_the_change},
    {"replaying_the_facts_of_a_session_rebuilds_the_same_slice",
     t_replaying_the_facts_of_a_session_rebuilds_the_same_slice})
