#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static items_menu before;

static unsigned outputs_of(evtest_rc result) {
    return result == EVTEST_OK ? changes_bench_outputs() : UINT32_MAX;
}

static unsigned pull_menu(int32_t gin_price, const char *espresso_name) {
    unsigned count = outputs_of(changes_bench_put_group(BENCH_COCKTAILS, "Коктейли")) + outputs_of(changes_bench_put_group(BENCH_HOT, "Hot drinks"));
    pos_put_item gin = changes_bench_item(BENCH_GIN, 0, gin_price, BENCH_COCKTAILS);
    pos_put_item hot = changes_bench_item(BENCH_ESPRESSO, BENCH_GIN, 200, BENCH_HOT);
    pos_put_item soft = changes_bench_item(BENCH_LEMONADE, BENCH_ESPRESSO, 400, BENCH_SOFT);
    pos_put_item mojito = changes_bench_item(BENCH_MOJITO, BENCH_LEMONADE, 750, BENCH_COCKTAILS);
    count += outputs_of(changes_bench_put_group(BENCH_SOFT, "Безалкохолни"));
    count += outputs_of(changes_bench_put_item(&gin)) + outputs_of(changes_bench_put_name(BENCH_GIN, "Gin tonic"));
    count += outputs_of(changes_bench_put_item(&hot)) + outputs_of(changes_bench_put_name(BENCH_ESPRESSO, espresso_name));
    count += outputs_of(changes_bench_put_item(&soft)) + outputs_of(changes_bench_put_name(BENCH_LEMONADE, "Лимонада"));
    count += outputs_of(changes_bench_put_item(&mojito)) + outputs_of(changes_bench_put_name(BENCH_MOJITO, "Мохито"));
    return count + outputs_of(changes_bench_pull_complete(BENCH_MOJITO, 4));
}

static void t_the_same_pull_twice_appends_nothing(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, pull_menu(650, "Espresso"), 0);
    CHECK_EQ_U64(test, bench_menu()->n_items, 4);
    CHECK_EQ_U64(test, bench_menu()->n_groups, 3);
}

static void t_a_pull_while_a_change_waits_keeps_the_requested_value(ctest_t *test) {
    pos_request_change reprice = bench_reprice(1, 700);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, pull_menu(650, "Espresso"), 0);
    CHECK_EQ_I64(test, bench_view(1)->price_cents, 700);
    CHECK_EQ_U64(test, bench_view(1)->sync, ITEMS_SYNC_WAITING);
    CHECK_EQ_U64(test, pull_menu(680, "Espresso"), 1);
    CHECK_EQ_I64(test, bench_view(1)->price_cents, 700);
    CHECK_EQ_U64(test, bench_view(1)->last, ITEMS_LAST_NONE);
    CHECK_EQ_I64(test, bench_menu()->items[0].price_cents, 680);
}

static void t_an_applied_change_is_confirmed_by_the_next_pull(ctest_t *test) {
    pos_request_change reprice = bench_reprice(1, 700);
    CHECK(test, bench_open_menu());
    (void)bench_request(&reprice);
    CHECK_EQ_U64(test, pull_menu(680, "Espresso"), 1);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    CHECK_EQ_I64(test, bench_view(1)->price_cents, 700);
    CHECK_EQ_U64(test, bench_view(1)->last, ITEMS_LAST_APPLIED);
    CHECK_EQ_U64(test, pull_menu(700, "Espresso"), 0);
    CHECK_EQ_U64(test, bench_view(1)->sync, ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, bench_view(1)->last, ITEMS_LAST_APPLIED);
}

static void t_a_failed_change_edited_and_requested_again_reaches_the_pos(ctest_t *test) {
    pos_request_change rename = bench_rename(2, "Еспресо двойно голямо");
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&rename), 2);
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Name is too long"), 1);
    CHECK(test, bench_named(2, "Espresso"));
    CHECK_EQ_U64(test, bench_view(2)->sync, ITEMS_SYNC_FAILED);
    rename = bench_rename(2, "Еспресо");
    CHECK_EQ_U64(test, bench_request(&rename), 2);
    CHECK_EQ_U64(test, bench_change(2)->rev, 2);
    CHECK_EQ_U64(test, bench_view(2)->sync, ITEMS_SYNC_WAITING);
    CHECK(test, bench_named(2, "Еспресо"));
    CHECK_EQ_U64(test, changes_bench_refused(1, 1, "Name is too long"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_STALE);
    CHECK_EQ_U64(test, changes_bench_done(1, 2, 0), 1);
    CHECK_EQ_U64(test, pull_menu(650, "Еспресо"), 0);
    CHECK_EQ_U64(test, bench_view(2)->sync, ITEMS_SYNC_ON_POS);
}

static void t_an_add_bound_by_a_pull_is_then_applied_without_a_duplicate(ctest_t *test) {
    pos_request_add add = changes_bench_add("Айрян", 300, BENCH_SOFT);
    pos_put_item put = changes_bench_item(60, BENCH_MOJITO, 300, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    changes_bench_copy(put.inv, sizeof put.inv, "CLUB-5");
    CHECK_EQ_U64(test, pull_menu(650, "Espresso"), 0);
    CHECK_EQ_U64(test, outputs_of(changes_bench_put_item(&put)), 2);
    CHECK_EQ_U64(test, outputs_of(changes_bench_put_name(60, "Айрян")), 1);
    CHECK_EQ_U64(test, bench_view(5)->last, ITEMS_LAST_NONE);
    CHECK_EQ_U64(test, bench_view(5)->sync, ITEMS_SYNC_WAITING);
    CHECK_EQ_U64(test, bench_change(5)->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 60), 1);
    CHECK_EQ_U64(test, bench_view(5)->sync, ITEMS_SYNC_ON_POS);
    CHECK_EQ_U64(test, bench_view(5)->last, ITEMS_LAST_APPLIED);
    CHECK_EQ_U64(test, changes_bench_key(60), 5);
    CHECK_EQ_U64(test, bench_menu()->n_items, 5);
    CHECK(test, bench_inv_is(5, "CLUB-5"));
    CHECK_EQ_U64(test, outputs_of(changes_bench_put_item(&put)), 0);
}

static void t_an_item_gone_while_its_change_waits_ends_the_change(ctest_t *test) {
    pos_request_change reprice = bench_reprice(4, 800);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, outputs_of(changes_bench_pull_complete(BENCH_LEMONADE, 3)), 1);
    CHECK_EQ_U64(test, bench_view(4)->sale, ITEMS_SALE_GONE);
    CHECK_EQ_U64(test, bench_view(4)->sync, ITEMS_SYNC_NONE);
    CHECK_EQ_U64(test, bench_change(4)->change, 0);
    CHECK_EQ_U64(test, changes_bench_done(1, 1, 0), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_UNKNOWN_CHANGE);
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_NOT_ON_POS);
    CHECK_EQ_U64(test, pull_menu(650, "Espresso"), 1);
    CHECK_EQ_U64(test, bench_view(4)->sale, ITEMS_SALE_ON);
    CHECK_EQ_I64(test, bench_view(4)->price_cents, 750);
}

static void first_session_requests(void) {
    static pos_request_add add;
    static pos_request_change reprice;
    static pos_request_change rename;
    add = changes_bench_add("Боза", 300, BENCH_SOFT);
    reprice = bench_reprice(2, 220);
    rename = bench_rename(2, "Еспресо");
    (void)bench_request_add(&add);
    (void)bench_request(&reprice);
    (void)bench_request(&rename);
}

static void run_scripted_session(void) {
    static pos_request_change retire;
    static pos_request_change bad;
    retire = changes_bench_sales(5, 1);
    bad = bench_reprice(99, 1);
    first_session_requests();
    (void)changes_bench_done(2, 1, 0);
    (void)changes_bench_done(2, 2, 0);
    (void)changes_bench_refused(1, 1, "Duplicate number");
    (void)bench_request(&retire);
    (void)bench_request(&bad);
    (void)pull_menu(660, "Еспресо");
}

static void t_replaying_the_facts_of_a_session_rebuilds_the_same_state(ctest_t *test) {
    CHECK(test, bench_open_menu());
    run_scripted_session();
    CHECK_EQ_U64(test, bench_menu()->n_items, 4);
    CHECK_EQ_U64(test, bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, bench_menu()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_view(1)->last, ITEMS_LAST_OUTSIDE);
    CHECK(test, bench_named(2, "Еспресо"));
    memcpy(&before, bench_menu(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(changes_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_menu(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("changes_scenario",
            {"the_same_pull_twice_appends_nothing", t_the_same_pull_twice_appends_nothing},
            {"a_pull_while_a_change_waits_keeps_the_requested_value", t_a_pull_while_a_change_waits_keeps_the_requested_value},
            {"an_applied_change_is_confirmed_by_the_next_pull", t_an_applied_change_is_confirmed_by_the_next_pull},
            {"a_failed_change_edited_and_requested_again_reaches_the_pos",
             t_a_failed_change_edited_and_requested_again_reaches_the_pos},
            {"an_add_bound_by_a_pull_is_then_applied_without_a_duplicate",
             t_an_add_bound_by_a_pull_is_then_applied_without_a_duplicate},
            {"an_item_gone_while_its_change_waits_ends_the_change", t_an_item_gone_while_its_change_waits_ends_the_change},
            {"replaying_the_facts_of_a_session_rebuilds_the_same_state",
             t_replaying_the_facts_of_a_session_rebuilds_the_same_state})
