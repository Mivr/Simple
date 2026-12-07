#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"
#include "systems/money/pos/changes/tests/changes_direct.h"

static uint8_t request_reason(const pos_request_change *request) {
    if (bench_request(request) != 1 || bench_kind(0) != POS_REJECTED) return 0;
    return bench_reason(0);
}

static const pos_change_set *change_set_fact(void) {
    return bench_set_fact(0);
}

static const pos_change_applied *applied_fact(void) {
    return bench_applied_fact(0);
}

static direct_sink sink;

static uint8_t direct_reason(const pos_request_change *request) {
    direct_call call = {.kind = POS_REQUEST_CHANGE, .payload = request, .payload_bytes = sizeof *request, .menu = bench_menu()};
    changes_direct_run(&call, &sink);
    return direct_rejected(&sink, 0).reason;
}

static void t_masks_flags_and_stray_fields_are_bad_command(ctest_t *test) {
    pos_request_change request = bench_reprice(1, 700);
    CHECK(test, bench_open_menu());
    request.mask = 0;
    request.price_cents = 0;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_reprice(1, 700);
    request.mask = POS_FIELD_PRICE | 16;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = changes_bench_sales(1, 2);
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_reprice(1, 700);
    request.reserved[0] = 1;
    CHECK_EQ_U64(test, direct_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_reprice(1, 700);
    request.name[55] = 'x';
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_rename(1, "Джин");
    request.price_cents = 5;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_rename(1, "Джин");
    request.group = BENCH_SOFT;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    request = bench_rename(1, "Джин");
    request.forbid = 1;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_rejected(0).key, 1);
    CHECK_EQ_U64(test, bench_rejected(0).command, POS_COMMAND_REQUEST_CHANGE);
}

static void t_unknown_keys_are_unknown_item(ctest_t *test) {
    pos_request_change request = bench_reprice(0, 700);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_UNKNOWN_ITEM);
    request.key = 99;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_UNKNOWN_ITEM);
}

static void t_deleted_and_gone_items_are_not_on_pos(ctest_t *test) {
    pos_put_item deleted = changes_bench_item(BENCH_GIN, 0, 650, BENCH_COCKTAILS);
    pos_request_change request = bench_reprice(1, 700);
    CHECK(test, bench_open_menu());
    deleted.status = POS_STATUS_DELETED;
    (void)changes_bench_put_item(&deleted);
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_NOT_ON_POS);
    (void)changes_bench_pull_complete(BENCH_LEMONADE, 3);
    request.key = 4;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_NOT_ON_POS);
}

static void t_bad_name_comes_before_bad_price_then_unknown_group(ctest_t *test) {
    pos_request_change request = bench_rename(1, " Джин");
    CHECK(test, bench_open_menu());
    request.mask = POS_FIELD_NAME | POS_FIELD_PRICE;
    request.price_cents = -1;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_NAME);
    request = bench_reprice(1, POS_PRICE_MAX_CENTS + 1);
    request.mask = POS_FIELD_PRICE | POS_FIELD_GROUP;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_BAD_PRICE);
    request = bench_regroup(1, 99);
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_UNKNOWN_GROUP);
}

static void t_requests_equal_to_the_view_are_no_change(ctest_t *test) {
    pos_request_change request = bench_rename(1, "Gin tonic");
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = bench_reprice(1, 650);
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = bench_regroup(1, BENCH_COCKTAILS);
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = changes_bench_sales(1, 0);
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_NO_CHANGE);
    request = bench_rename(1, "gin tonic");
    CHECK_EQ_U64(test, bench_request(&request), 2);
}

static void t_no_change_compares_with_a_waiting_change_on_top(ctest_t *test) {
    pos_request_change retire = changes_bench_sales(2, 1);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&retire), 1);
    CHECK_EQ_U64(test, request_reason(&retire), POS_REJECT_NO_CHANGE);
    CHECK_EQ_U64(test, bench_rejected(0).change, 1);
}

static void t_one_of_several_groups_is_not_the_same_group(ctest_t *test) {
    pos_put_item two = changes_bench_item(BENCH_GIN, 0, 650, BENCH_COCKTAILS);
    pos_request_change request = bench_regroup(1, BENCH_COCKTAILS);
    CHECK(test, bench_open_menu());
    two.groups[1] = BENCH_SOFT;
    two.n_groups = 2;
    (void)changes_bench_put_item(&two);
    CHECK_EQ_U64(test, bench_request(&request), 1);
    CHECK_EQ_U64(test, change_set_fact()->group, BENCH_COCKTAILS);
}

static void t_a_rename_to_a_name_on_sale_in_the_group_is_a_duplicate(ctest_t *test) {
    pos_request_change request = bench_rename(4, "GIN TONIC");
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, 1);
    request = bench_regroup(2, BENCH_SOFT);
    CHECK_EQ_U64(test, bench_request(&request), 1);
    request = bench_rename(3, "Espresso");
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, 2);
}

static void t_restore_checks_duplicates_and_retire_does_not(ctest_t *test) {
    pos_put_item retired = changes_bench_item(50, BENCH_MOJITO, 650, BENCH_COCKTAILS);
    pos_request_change request = changes_bench_sales(5, 0);
    CHECK(test, bench_open_menu());
    retired.forbid = 1;
    (void)changes_bench_put_item(&retired);
    (void)changes_bench_put_name(50, "Gin Tonic");
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, 1);
    request = bench_rename(5, "Мохито");
    CHECK_EQ_U64(test, bench_request(&request), 2);
}

static void t_a_price_only_change_ignores_old_duplicates(ctest_t *test) {
    pos_request_change request = bench_reprice(5, 700);
    CHECK(test, bench_open_menu());
    changes_bench_pull(&(bench_row){50, BENCH_MOJITO, 650, BENCH_COCKTAILS, "Gin tonic"});
    CHECK_EQ_U64(test, bench_request(&request), 1);
    request = bench_regroup(5, BENCH_COCKTAILS);
    request.mask = POS_FIELD_GROUP | POS_FIELD_PRICE;
    request.price_cents = 710;
    CHECK_EQ_U64(test, request_reason(&request), POS_REJECT_DUPLICATE_NAME);
}

static void t_two_requests_merge_into_one_change_with_rev_2(ctest_t *test) {
    static pos_request_change reprice;
    reprice = bench_reprice(2, 220);
    static pos_request_change rename;
    rename = bench_rename(2, "Еспресо");
    pos_change_set set;
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, change_set_fact()->rev, 1);
    CHECK_EQ_U64(test, change_set_fact()->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, change_set_fact()->tax_group, 0);
    CHECK_EQ_U64(test, bench_request(&rename), 2);
    set = *change_set_fact();
    CHECK_EQ_U64(test, set.change, 1);
    CHECK_EQ_U64(test, set.rev, 2);
    CHECK_EQ_U64(test, set.mask, POS_FIELD_PRICE | POS_FIELD_NAME);
    CHECK_EQ_I64(test, set.price_cents, 220);
    CHECK_EQ_U64(test, bench_kind(1), POS_CHANGE_NAMED);
    CHECK_EQ_U64(test, bench_menu()->n_changes, 1);
    CHECK(test, bench_named(2, "Еспресо"));
    CHECK_EQ_I64(test, bench_view(2)->price_cents, 220);
    CHECK_EQ_U64(test, bench_view(2)->sync, ITEMS_SYNC_WAITING);
}

static void t_a_waiting_add_absorbs_an_update_and_a_retire(ctest_t *test) {
    static pos_request_add add;
    add = changes_bench_add("Боза", 300, BENCH_SOFT);
    static pos_request_change rename;
    rename = bench_rename(5, "Боза студена");
    static pos_request_change retire;
    retire = changes_bench_sales(5, 1);
    CHECK(test, bench_open_menu());
    (void)bench_request_add(&add);
    CHECK_EQ_U64(test, bench_request(&rename), 2);
    CHECK_EQ_U64(test, change_set_fact()->kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, change_set_fact()->mask, POS_FIELDS_ALL);
    CHECK_EQ_U64(test, change_set_fact()->tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, bench_request(&retire), 1);
    CHECK_EQ_U64(test, change_set_fact()->rev, 3);
    CHECK_EQ_U64(test, change_set_fact()->forbid, 1);
    CHECK_EQ_U64(test, bench_view(5)->sale, ITEMS_SALE_RETIRED);
    CHECK(test, bench_named(5, "Боза студена"));
}

static void t_done_with_the_current_rev_ends_the_change(ctest_t *test) {
    pos_request_change rename = bench_rename(2, "Еспресо");
    pos_change_applied applied;
    CHECK(test, bench_open_menu());
    (void)bench_request(&rename);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    applied = *applied_fact();
    CHECK_EQ_U64(test, applied.outcome, POS_APPLIED_DONE);
    CHECK_EQ_U64(test, applied.pos_id, BENCH_ESPRESSO);
    CHECK_EQ_U64(test, applied.key, 2);
    CHECK_EQ_STR(test, bench_menu()->items[1].name, "Еспресо");
    CHECK_EQ_U64(test, bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, bench_view(2)->last, ITEMS_LAST_APPLIED);
    CHECK_EQ_U64(test, bench_view(2)->sync, ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, changes_bench_put_name(BENCH_ESPRESSO, "Еспресо"), 0);
}

static void t_done_with_an_older_rev_keeps_the_change_waiting(ctest_t *test) {
    static pos_request_add add;
    add = changes_bench_add("Боза", 300, BENCH_SOFT);
    static pos_request_change reprice;
    reprice = bench_reprice(5, 320);
    CHECK(test, bench_open_menu());
    (void)bench_request_add(&add);
    (void)bench_request(&reprice);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 240), 1);
    CHECK_EQ_U64(test, applied_fact()->outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(test, bench_change(5)->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, bench_change(5)->state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, bench_change(5)->pos_id, 240);
    CHECK_EQ_U64(test, changes_bench_done(1, 2, 240), 1);
    CHECK_EQ_U64(test, applied_fact()->outcome, POS_APPLIED_DONE);
    CHECK_EQ_I64(test, bench_menu()->items[4].price_cents, 320);
    CHECK_EQ_U64(test, bench_menu()->items[4].tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, bench_view(5)->flags, 0);
}

static void t_done_rejects_bad_unknown_stale_and_taken(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_request_change reprice = bench_reprice(2, 220);
    CHECK(test, bench_open_menu());
    (void)bench_request_add(&add);
    (void)bench_request(&reprice);
    CHECK_EQ_U64(test, changes_bench_done(0, 1, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, changes_bench_done(1, 0, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, changes_bench_done(9, 1, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(test, changes_bench_done(1, 2, 240), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(test, bench_rejected(0).change, 1);
    CHECK_EQ_U64(test, bench_rejected(0).key, 5);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, 240);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, BENCH_GIN), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_ID_TAKEN);
    CHECK_EQ_U64(test, changes_bench_done(2, 1, BENCH_GIN), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, changes_bench_done(2, 1, BENCH_ESPRESSO), 1);
    CHECK_EQ_U64(test, applied_fact()->outcome, POS_APPLIED_DONE);
}

static void t_done_reserved_bytes_are_bad_command(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 220);
    pos_change_done done = {.change = 1, .rev = 1, .reserved = 3};
    direct_call call = {.kind = POS_CHANGE_DONE, .payload = &done, .payload_bytes = sizeof done};
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    call.menu = bench_menu();
    changes_direct_run(&call, &sink);
    CHECK_EQ_U64(test, direct_rejected(&sink, 0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, direct_rejected(&sink, 0).change, 1);
}

static void t_refused_with_the_current_rev_fails_the_change(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 220);
    items_view view;
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Item is locked"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_FAILED);
    view = *bench_view(2);
    CHECK_EQ_U64(test, view.sync, ITEMS_SYNC_FAILED);
    CHECK(test, changes_bench_is(view.reason, "Item is locked"));
    CHECK_EQ_I64(test, view.price_cents, 200);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Again"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_UNKNOWN_CHANGE);
}

static void t_refused_with_another_rev_is_stale(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 220);
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    reprice.price_cents = 230;
    (void)bench_request(&reprice);
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Item is locked"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(test, changes_bench_refused(1, 3, "Item is locked"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(test, changes_bench_refused(0, 2, "x"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, changes_bench_refused(1, 0, "x"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, bench_change(2)->state, POS_STATE_WAITING);
}

static void t_an_invalid_reason_is_stored_empty(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 220);
    items_view view;
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Bad \xFF byte"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_FAILED);
    view = *bench_view(2);
    CHECK_EQ_U64(test, view.sync, ITEMS_SYNC_FAILED);
    CHECK_EQ_U64(test, view.reason.len, 0);
}

static void t_a_failed_change_is_retried_by_any_request(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 220);
    pos_request_change same = bench_reprice(2, 200);
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    (void)changes_bench_refused(1, 1, "Item is locked");
    CHECK_EQ_U64(test, bench_request(&same), 1);
    CHECK_EQ_U64(test, change_set_fact()->rev, 2);
    CHECK_EQ_U64(test, change_set_fact()->change, 1);
    CHECK_EQ_U64(test, bench_change(2)->state, POS_STATE_WAITING);
    CHECK_EQ_I64(test, bench_view(2)->price_cents, 200);
}

static void t_retiring_a_failed_add_drops_it(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_request_change retire = changes_bench_sales(5, 1);
    CHECK(test, bench_open_menu());
    (void)bench_request_add(&add);
    (void)changes_bench_refused(1, 1, "Duplicate number");
    CHECK_EQ_U64(test, bench_view(5)->sync, ITEMS_SYNC_FAILED);
    CHECK(test, bench_named(5, "Боза"));
    CHECK_EQ_U64(test, bench_request(&retire), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_ITEM_DROPPED);
    CHECK_EQ_U64(test, bench_menu()->n_items, 4);
    CHECK_EQ_U64(test, bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, bench_view(5)->key, UINT32_MAX);
}

static void t_retiring_a_failed_update_retries_it(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 220);
    pos_request_change retire = changes_bench_sales(2, 1);
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    (void)changes_bench_refused(1, 1, "Item is locked");
    CHECK_EQ_U64(test, bench_request(&retire), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_SET);
    CHECK_EQ_U64(test, change_set_fact()->mask, POS_FIELD_PRICE | POS_FIELD_SALES);
}

CTEST_SUITE("changes_change",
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
