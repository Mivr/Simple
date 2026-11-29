#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog;

static void reset_menu(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
}

static uint8_t request_reason(const pos_request_change_t *request) {
    if (posfx_request(&g_catalog, request) != 1 || posfx_type(0) != POS_REJECTED) return 0;
    return posfx_reason(0);
}

static pos_change_set_t change_set_fact(void) {
    pos_change_set_t set;
    memset(&set, 0xFF, sizeof set);
    (void)ev_get(posfx_fact(0), pos_type(POS_CHANGE_SET), &set, sizeof set);
    return set;
}

static pos_change_applied_t applied_fact(void) {
    pos_change_applied_t applied;
    memset(&applied, 0xFF, sizeof applied);
    (void)ev_get(posfx_fact(0), pos_type(POS_CHANGE_APPLIED), &applied, sizeof applied);
    return applied;
}

static void t_masks_flags_and_stray_fields_are_bad_command(ctest_t *t) {
    pos_request_change_t request = posfx_reprice(1, 700);
    reset_menu();
    request.mask = 0;
    request.price_cents = 0;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_reprice(1, 700);
    request.mask = POS_FIELD_PRICE | 16;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_sales(1, 2);
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_reprice(1, 700);
    request.reserved[0] = 1;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_reprice(1, 700);
    request.name[55] = 'x';
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_rename(1, "Джин");
    request.price_cents = 5;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_rename(1, "Джин");
    request.group = POSFX_SOFT;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = posfx_rename(1, "Джин");
    request.forbid = 1;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_rejected(0).key, 1);
    CHECK_EQ_U64(t, posfx_rejected(0).command, POS_REQUEST_CHANGE);
}

static void t_unknown_keys_are_unknown_item(ctest_t *t) {
    pos_request_change_t request = posfx_reprice(0, 700);
    reset_menu();
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_UNKNOWN_ITEM);
    request.key = 99;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_UNKNOWN_ITEM);
}

static void t_deleted_and_gone_items_are_not_on_pos(ctest_t *t) {
    pos_put_item_t deleted = posfx_item(POSFX_GIN, 0, 650, POSFX_COCKTAILS);
    pos_request_change_t request = posfx_reprice(1, 700);
    reset_menu();
    deleted.status = POS_STATUS_DELETED;
    (void)posfx_put_item(&g_catalog, &deleted);
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_NOT_ON_POS);
    (void)posfx_pull_complete(&g_catalog, POSFX_LEMONADE, 3);
    request.key = 4;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_NOT_ON_POS);
}

static void t_bad_name_comes_before_bad_price_then_unknown_group(ctest_t *t) {
    pos_request_change_t request = posfx_rename(1, " Джин");
    reset_menu();
    request.mask = POS_FIELD_NAME | POS_FIELD_PRICE;
    request.price_cents = -1;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_NAME);
    request = posfx_reprice(1, POS_PRICE_MAX_CENTS + 1);
    request.mask = POS_FIELD_PRICE | POS_FIELD_GROUP;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_BAD_PRICE);
    request = posfx_regroup(1, 99);
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_UNKNOWN_GROUP);
}

static void t_requests_equal_to_the_view_are_no_change(ctest_t *t) {
    pos_request_change_t request = posfx_rename(1, "Gin tonic");
    reset_menu();
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = posfx_reprice(1, 650);
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = posfx_regroup(1, POSFX_COCKTAILS);
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = posfx_sales(1, 0);
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = posfx_rename(1, "gin tonic");
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &request), 2);
}

static void t_no_change_compares_with_a_waiting_change_on_top(ctest_t *t) {
    pos_request_change_t retire = posfx_sales(2, 1);
    reset_menu();
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &retire), 1);
    CHECK_EQ_U64(t, request_reason(&retire), POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 1);
}

static void t_one_of_several_groups_is_not_the_same_group(ctest_t *t) {
    pos_put_item_t two = posfx_item(POSFX_GIN, 0, 650, POSFX_COCKTAILS);
    pos_request_change_t request = posfx_regroup(1, POSFX_COCKTAILS);
    reset_menu();
    two.groups[1] = POSFX_SOFT;
    two.n_groups = 2;
    (void)posfx_put_item(&g_catalog, &two);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &request), 1);
    CHECK_EQ_U64(t, change_set_fact().group, POSFX_COCKTAILS);
}

static void t_a_rename_to_a_name_on_sale_in_the_group_is_a_duplicate(ctest_t *t) {
    pos_request_change_t request = posfx_rename(4, "GIN TONIC");
    reset_menu();
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 1);
    request = posfx_regroup(2, POSFX_SOFT);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &request), 1);
    request = posfx_rename(3, "Espresso");
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 2);
}

static void t_restore_checks_duplicates_and_retire_does_not(ctest_t *t) {
    pos_put_item_t retired = posfx_item(50, POSFX_MOJITO, 650, POSFX_COCKTAILS);
    pos_request_change_t request = posfx_sales(5, 0);
    reset_menu();
    retired.forbid = 1;
    (void)posfx_put_item(&g_catalog, &retired);
    (void)posfx_put_name(&g_catalog, 50, "Gin Tonic");
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 1);
    request = posfx_rename(5, "Мохито");
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &request), 2);
}

static void t_a_price_only_change_ignores_old_duplicates(ctest_t *t) {
    pos_request_change_t request = posfx_reprice(5, 700);
    reset_menu();
    posfx_pull(&g_catalog, 50, POSFX_MOJITO, 650, POSFX_COCKTAILS, "Gin tonic");
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &request), 1);
    request = posfx_regroup(5, POSFX_COCKTAILS);
    request.mask = POS_FIELD_GROUP | POS_FIELD_PRICE;
    request.price_cents = 710;
    CHECK_EQ_U64(t, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
}

static void t_two_requests_merge_into_one_change_with_rev_2(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_request_change_t rename = posfx_rename(2, "Еспресо");
    pos_change_set_t set;
    reset_menu();
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &reprice), 1);
    CHECK_EQ_U64(t, change_set_fact().rev, 1);
    CHECK_EQ_U64(t, change_set_fact().kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, change_set_fact().tax_group, 0);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &rename), 2);
    set = change_set_fact();
    CHECK_EQ_U64(t, set.change, 1);
    CHECK_EQ_U64(t, set.rev, 2);
    CHECK_EQ_U64(t, set.mask, POS_FIELD_PRICE | POS_FIELD_NAME);
    CHECK_EQ_I64(t, set.price_cents, 220);
    CHECK_EQ_U64(t, posfx_type(1), POS_CHANGE_NAMED);
    CHECK_EQ_U64(t, g_catalog.n_changes, 1);
    CHECK(t, posfx_named(&g_catalog, 2, "Еспресо"));
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 2), 220);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 2), POS_SYNC_WAITING);
}

static void t_a_waiting_add_absorbs_an_update_and_a_retire(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_request_change_t rename = posfx_rename(5, "Боза студена");
    pos_request_change_t retire = posfx_sales(5, 1);
    reset_menu();
    (void)posfx_request_add(&g_catalog, &add);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &rename), 2);
    CHECK_EQ_U64(t, change_set_fact().kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, change_set_fact().mask, POS_FIELDS_ALL);
    CHECK_EQ_U64(t, change_set_fact().tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &retire), 1);
    CHECK_EQ_U64(t, change_set_fact().rev, 3);
    CHECK_EQ_U64(t, change_set_fact().forbid, 1);
    CHECK_EQ_U64(t, posfx_sale(&g_catalog, 5), POS_SALE_RETIRED);
    CHECK(t, posfx_named(&g_catalog, 5, "Боза студена"));
}

static void t_done_with_the_current_rev_ends_the_change(ctest_t *t) {
    pos_request_change_t rename = posfx_rename(2, "Еспресо");
    pos_change_applied_t applied;
    reset_menu();
    (void)posfx_request(&g_catalog, &rename);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 0), 1);
    applied = applied_fact();
    CHECK_EQ_U64(t, applied.outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(t, applied.pos_id, POSFX_ESPRESSO);
    CHECK_EQ_U64(t, applied.key, 2);
    CHECK_EQ_STR(t, g_catalog.items[1].name, "Еспресо");
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
    CHECK_EQ_U64(t, posfx_last(&g_catalog, 2), POS_LAST_APPLIED);
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 2), POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, posfx_put_name(&g_catalog, POSFX_ESPRESSO, "Еспресо"), 0);
}

static void t_done_with_an_older_rev_keeps_the_change_waiting(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_request_change_t reprice = posfx_reprice(5, 320);
    reset_menu();
    (void)posfx_request_add(&g_catalog, &add);
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 240), 1);
    CHECK_EQ_U64(t, applied_fact().outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(t, posfx_change_kind(&g_catalog, 5), POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, posfx_change_state(&g_catalog, 5), POS_STATE_WAITING);
    CHECK_EQ_U64(t, posfx_change_pos_id(&g_catalog, 5), 240);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 2, 240), 1);
    CHECK_EQ_U64(t, applied_fact().outcome, POS_APPLIED_DONE);
    CHECK_EQ_I64(t, g_catalog.items[4].price_cents, 320);
    CHECK_EQ_U64(t, g_catalog.items[4].tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, posfx_flags(&g_catalog, 5), 0);
}

static void t_done_rejects_bad_unknown_stale_and_taken(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_request_change_t reprice = posfx_reprice(2, 220);
    reset_menu();
    (void)posfx_request_add(&g_catalog, &add);
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 0, 1, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 0, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 9, 1, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 2, 240), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(t, posfx_rejected(0).change, 1);
    CHECK_EQ_U64(t, posfx_rejected(0).key, 5);
    CHECK_EQ_U64(t, posfx_rejected(0).pos_id, 240);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, POSFX_GIN), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_ID_TAKEN);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 2, 1, POSFX_GIN), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 2, 1, POSFX_ESPRESSO), 1);
    CHECK_EQ_U64(t, applied_fact().outcome, POS_APPLIED_DONE);
}

static void t_done_reserved_bytes_are_bad_command(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_change_done_t done = {1, 1, 0, 3};
    ev_t command = posfx_ev(POS_CHANGE_DONE, &done, sizeof done);
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, posfx_send(&g_catalog, &command), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
}

static void t_refused_with_the_current_rev_fails_the_change(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_view_t view;
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 1, "Item is locked"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CHANGE_FAILED);
    view = posfx_view(&g_catalog, 2);
    CHECK_EQ_U64(t, view.sync, POS_SYNC_FAILED);
    CHECK(t, posfx_is(view.reason, "Item is locked"));
    CHECK_EQ_I64(t, view.price_cents, 200);
    CHECK_EQ_U64(t, posfx_done(&g_catalog, 1, 1, 0), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 1, "Again"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_refused_with_another_rev_is_stale(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    reprice.price_cents = 230;
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 1, "Item is locked"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 3, "Item is locked"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 0, 2, "x"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 0, "x"), 1);
    CHECK_EQ_U64(t, posfx_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(t, posfx_change_state(&g_catalog, 2), POS_STATE_WAITING);
}

static void t_an_invalid_reason_is_stored_empty(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_view_t view;
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    CHECK_EQ_U64(t, posfx_refused(&g_catalog, 1, 1, "Bad \xFF byte"), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CHANGE_FAILED);
    view = posfx_view(&g_catalog, 2);
    CHECK_EQ_U64(t, view.sync, POS_SYNC_FAILED);
    CHECK_EQ_U64(t, view.reason.len, 0);
}

static void t_a_failed_change_is_retried_by_any_request(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_request_change_t same = posfx_reprice(2, 200);
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    (void)posfx_refused(&g_catalog, 1, 1, "Item is locked");
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &same), 1);
    CHECK_EQ_U64(t, change_set_fact().rev, 2);
    CHECK_EQ_U64(t, change_set_fact().change, 1);
    CHECK_EQ_U64(t, posfx_change_state(&g_catalog, 2), POS_STATE_WAITING);
    CHECK_EQ_I64(t, posfx_price(&g_catalog, 2), 200);
}

static void t_retiring_a_failed_add_drops_it(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_request_change_t retire = posfx_sales(5, 1);
    reset_menu();
    (void)posfx_request_add(&g_catalog, &add);
    (void)posfx_refused(&g_catalog, 1, 1, "Duplicate number");
    CHECK_EQ_U64(t, posfx_sync(&g_catalog, 5), POS_SYNC_FAILED);
    CHECK(t, posfx_named(&g_catalog, 5, "Боза"));
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &retire), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_ITEM_DROPPED);
    CHECK_EQ_U64(t, g_catalog.n_items, 4);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
    CHECK(t, !pos_view(&g_catalog, 5, &(pos_view_t){0}));
}

static void t_retiring_a_failed_update_retries_it(ctest_t *t) {
    pos_request_change_t reprice = posfx_reprice(2, 220);
    pos_request_change_t retire = posfx_sales(2, 1);
    reset_menu();
    (void)posfx_request(&g_catalog, &reprice);
    (void)posfx_refused(&g_catalog, 1, 1, "Item is locked");
    CHECK_EQ_U64(t, posfx_request(&g_catalog, &retire), 1);
    CHECK_EQ_U64(t, posfx_type(0), POS_CHANGE_SET);
    CHECK_EQ_U64(t, change_set_fact().mask, POS_FIELD_PRICE | POS_FIELD_SALES);
}

CTEST_SUITE("catalog_change",
    {"masks_flags_and_stray_fields_are_bad_command", t_masks_flags_and_stray_fields_are_bad_command},
    {"unknown_keys_are_unknown_item", t_unknown_keys_are_unknown_item},
    {"deleted_and_gone_items_are_not_on_pos", t_deleted_and_gone_items_are_not_on_pos},
    {"bad_name_comes_before_bad_price_then_unknown_group", t_bad_name_comes_before_bad_price_then_unknown_group},
    {"requests_equal_to_the_view_are_no_change", t_requests_equal_to_the_view_are_no_change},
    {"no_change_compares_with_a_waiting_change_on_top", t_no_change_compares_with_a_waiting_change_on_top},
    {"one_of_several_groups_is_not_the_same_group", t_one_of_several_groups_is_not_the_same_group},
    {"a_rename_to_a_name_on_sale_in_the_group_is_a_duplicate",
     t_a_rename_to_a_name_on_sale_in_the_group_is_a_duplicate},
    {"restore_checks_duplicates_and_retire_does_not", t_restore_checks_duplicates_and_retire_does_not},
    {"a_price_only_change_ignores_old_duplicates", t_a_price_only_change_ignores_old_duplicates},
    {"two_requests_merge_into_one_change_with_rev_2", t_two_requests_merge_into_one_change_with_rev_2},
    {"a_waiting_add_absorbs_an_update_and_a_retire", t_a_waiting_add_absorbs_an_update_and_a_retire},
    {"done_with_the_current_rev_ends_the_change", t_done_with_the_current_rev_ends_the_change},
    {"done_with_an_older_rev_keeps_the_change_waiting", t_done_with_an_older_rev_keeps_the_change_waiting},
    {"done_rejects_bad_unknown_stale_and_taken", t_done_rejects_bad_unknown_stale_and_taken},
    {"done_reserved_bytes_are_bad_command", t_done_reserved_bytes_are_bad_command},
    {"refused_with_the_current_rev_fails_the_change", t_refused_with_the_current_rev_fails_the_change},
    {"refused_with_another_rev_is_stale", t_refused_with_another_rev_is_stale},
    {"an_invalid_reason_is_stored_empty", t_an_invalid_reason_is_stored_empty},
    {"a_failed_change_is_retried_by_any_request", t_a_failed_change_is_retried_by_any_request},
    {"retiring_a_failed_add_drops_it", t_retiring_a_failed_add_drops_it},
    {"retiring_a_failed_update_retries_it", t_retiring_a_failed_update_retries_it})
