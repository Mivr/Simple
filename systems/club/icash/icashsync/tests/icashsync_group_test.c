#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

enum {
    NOON = 1767268800,
    MARK = NOON - 4 * 3600,
    ASKED = NOON + 100,
    MENU = 150,
    NEW_GROUP = SHUB_GROUP + 1,
    CATEGORY_KEY = 1
};

static pos_slice_t g_before;

static void check_invariants(ctest_t *t) {
    CHECK_EQ_U64(t, shub_stats.icash_facts, 0);
    CHECK(t, shub_stats.max_tick_events <= ICASH_MAX_EMIT);
    CHECK(t, shub_stats.max_input_events <= ICASH_MAX_EMIT);
    CHECK_EQ_U64(t, shub_stats.failed_runs, 0);
    CHECK_EQ_U64(t, shub_stats.lost_signals, 0);
    CHECK(t, shub_one_call_per_second());
}

static uint16_t op_from(int64_t from_utc, size_t nth) {
    size_t index;
    for (index = 0; index < shub_pos.n_calls; index++) {
        if (shub_pos.calls[index].login || shub_pos.calls[index].at_utc < from_utc) continue;
        if (nth-- == 0) return shub_pos.calls[index].op;
    }
    return ICASH_OP_NONE;
}

static void a_menu_of(size_t count) {
    char name[32];
    size_t index;
    for (index = 0; index < count; index++) {
        (void)snprintf(name, sizeof name, "Invented Item %zu", index);
        shub_item((uint32_t)(SHUB_FIRST_POS_ID + index), (int32_t)(100 + index), name);
    }
}

static bool item_is_mirrored(const shub_item_t *item) {
    pos_view_t view;
    uint32_t key = pos_key_of_pos_id(shub_catalog(), item->pos_id);
    if (key == 0 || !pos_view(shub_catalog(), key, &view)) return false;
    if (view.price_cents != item->price_cents || view.sync != POS_SYNC_ON_POS) return false;
    if (view.n_groups != 1 || view.groups[0] != SHUB_GROUP) return false;
    return view.name.len == strlen(item->name) && memcmp(view.name.ptr, item->name, view.name.len) == 0;
}

static size_t items_mirrored(void) {
    size_t index, count = 0;
    for (index = 0; index < shub_pos.n_items; index++) {
        if (item_is_mirrored(&shub_pos.items[index])) count++;
    }
    return count;
}

static bool complete_in_sales(uint32_t receipt) {
    const sales_kept_t *kept = sales_receipt(shub_sales(), receipt);
    return kept != NULL && kept->status == SALES_STATUS_COMPLETE;
}

static void t_a_cold_start_still_fills_products_and_receipts_as_before(ctest_t *t) {
    sales_taken_up_to_t taken = {MARK};
    pos_category_info_t drinks;
    CHECK(t, shub_open());
    a_menu_of(MENU);
    (void)shub_command(SALES_PUT_TAKEN_UP_TO, &taken, sizeof taken);
    shub_receipt(7002, MARK - 600);
    shub_receipt(7003, MARK + 600);
    CHECK_EQ_U64(t, shub_ticks(NOON, NOON + 9, 1), 9);
    CHECK(t, shub_pos.calls[0].login);
    CHECK_EQ_U64(t, shub_pos.calls[0].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[1].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[2].op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, shub_pos.calls[2].arg.offset, 0);
    CHECK_EQ_U64(t, shub_pos.calls[3].op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, shub_pos.calls[3].arg.offset, ICASH_PAGE_ROWS);
    CHECK_EQ_U64(t, shub_pos.calls[4].op, ICASH_OP_COMPLETED);
    CHECK(t, pos_menu_read(shub_catalog()));
    CHECK_EQ_U64(t, items_mirrored(), MENU);
    CHECK(t, complete_in_sales(7002));
    CHECK(t, complete_in_sales(7003));
    CHECK(t, pos_category(shub_catalog(), SHUB_GROUP, &drinks));
    CHECK_EQ_U64(t, drinks.sync, POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, shub_sync()->groups_listed, 1);
    CHECK(t, shub_replay_rebuilds());
    check_invariants(t);
}

static void t_a_second_pull_changes_nothing_in_the_catalog(ctest_t *t) {
    CHECK(t, shub_open());
    a_menu_of(3);
    (void)shub_ticks(NOON, NOON + 30, 1);
    g_before = *shub_catalog();
    (void)shub_ticks(NOON + 30, NOON + ICASH_CATALOG_S + 30, 1);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_GROUPS), 2);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_ITEMS), 2);
    CHECK_EQ_MEM(t, shub_catalog(), sizeof g_before, &g_before, sizeof g_before);
    check_invariants(t);
}

static bool warm(void) {
    if (!shub_open()) return false;
    a_menu_of(2);
    (void)shub_ticks(NOON, ASKED, 1);
    return pos_menu_read(shub_catalog()) && shub_pos.n_calls == 6 && shub_sync()->groups_listed == 1;
}

static uint32_t new_category(void) {
    if (!shub_request_category("Invented Specials")) return 0;
    return pos_category_of_key(shub_catalog(), CATEGORY_KEY);
}

static uint32_t waiting_or_failed(void) {
    uint32_t waiting = 0, failed = 0, category_waiting = 0, category_failed = 0;
    pos_change_counts(shub_catalog(), &waiting, &failed);
    pos_category_change_counts(shub_catalog(), &category_waiting, &category_failed);
    return waiting + failed + category_waiting + category_failed;
}

static void t_a_new_category_reaches_the_pos_before_the_product_in_it(ctest_t *t) {
    pos_view_t view;
    uint32_t local;
    CHECK(t, warm());
    local = new_category();
    CHECK(t, pos_group_is_local(local));
    CHECK(t, shub_request_add_into(650, "Invented Shot", local));
    (void)shub_ticks(ASKED, ASKED + 10, 1);
    CHECK_EQ_U64(t, op_from(ASKED, 0), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(t, op_from(ASKED, 1), ICASH_OP_ADD);
    CHECK_EQ_U64(t, op_from(ASKED, 2), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, op_from(ASKED, 3), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, shub_pos.n_groups, 2);
    CHECK_EQ_U64(t, shub_pos.items[2].group, NEW_GROUP);
    CHECK_EQ_U64(t, pos_category_of_key(shub_catalog(), CATEGORY_KEY), NEW_GROUP);
    CHECK(t, pos_view(shub_catalog(), pos_key_of_pos_id(shub_catalog(), shub_pos.items[2].pos_id), &view));
    CHECK_EQ_U64(t, view.groups[0], NEW_GROUP);
    CHECK_EQ_U64(t, waiting_or_failed(), 0);
    CHECK_EQ_U64(t, shub_sync()->waiting, 0);
    check_invariants(t);
}

static void t_a_lost_category_add_is_bound_by_name_and_not_made_twice(ctest_t *t) {
    pos_category_info_t info;
    CHECK(t, warm());
    CHECK(t, new_category() != 0);
    shub_pos.fail_op = ICASH_OP_GROUP_ADD;
    shub_pos.fail_outcome = CLUB_NET_TIMEOUT;
    shub_pos.fail_times = 1;
    shub_pos.fail_lands = true;
    (void)shub_ticks(ASKED, ASKED + 200, 1);
    CHECK_EQ_U64(t, op_from(ASKED, 0), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(t, op_from(ASKED, 1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, op_from(ASKED, 2), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, op_from(ASKED, 3), ICASH_OP_GROUP_UPDATE);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_GROUP_ADD), 1);
    CHECK_EQ_U64(t, shub_pos.n_groups, 2);
    CHECK_EQ_U64(t, pos_category_of_key(shub_catalog(), CATEGORY_KEY), NEW_GROUP);
    CHECK(t, pos_category(shub_catalog(), NEW_GROUP, &info));
    CHECK_EQ_U64(t, info.sync, POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, waiting_or_failed(), 0);
    check_invariants(t);
}

static void known_drinks(void) {
    pos_group_t group;
    pos_put_item_t item;
    memset(&group, 0, sizeof group);
    memset(&item, 0, sizeof item);
    group.group = SHUB_GROUP;
    memcpy(group.name, "Drinks", 6);
    item.pos_id = SHUB_FIRST_POS_ID;
    item.price_cents = 100;
    item.tax_group = SHUB_TAX_GROUP;
    item.unit = SHUB_UNIT;
    item.groups[0] = SHUB_GROUP;
    item.n_groups = 1;
    memcpy(item.inv, shub_pos.items[0].inv, POS_INV_BYTES);
    (void)shub_command(POS_PUT_GROUP, &group, sizeof group);
    (void)shub_command(POS_PUT_ITEM, &item, sizeof item);
}

static void t_a_failing_group_list_holds_back_category_pushes_only(ctest_t *t) {
    CHECK(t, shub_open());
    a_menu_of(2);
    known_drinks();
    CHECK(t, new_category() != 0);
    CHECK(t, shub_request_add_into(650, "Invented Cola", SHUB_GROUP));
    shub_pos.fail_op = ICASH_OP_GROUPS;
    shub_pos.fail_outcome = CLUB_NET_BAD_ANSWER;
    shub_pos.fail_times = 1;
    (void)shub_ticks(NOON, NOON + 120, 1);
    CHECK(t, shub_pos.calls[0].login);
    CHECK_EQ_U64(t, shub_pos.calls[1].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[2].op, ICASH_OP_ITEMS);
    CHECK_EQ_I64(t, shub_pos.calls[2].at_utc, shub_pos.calls[1].at_utc + ICASH_RETRY_BASE_S);
    CHECK_EQ_U64(t, shub_pos.calls[3].op, ICASH_OP_ADD);
    CHECK_EQ_U64(t, shub_pos.calls[4].op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, shub_pos.calls[5].op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, shub_pos.calls[6].op, ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_GROUP_ADD), 1);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_GROUPS), 3);
    CHECK_EQ_U64(t, shub_calls(ICASH_OP_ITEMS), 3);
    CHECK_EQ_U64(t, waiting_or_failed(), 0);
    check_invariants(t);
}

CTEST_SUITE("icashsync_group",
            {"a_cold_start_still_fills_products_and_receipts_as_before",
             t_a_cold_start_still_fills_products_and_receipts_as_before},
            {"a_second_pull_changes_nothing_in_the_catalog", t_a_second_pull_changes_nothing_in_the_catalog},
            {"a_new_category_reaches_the_pos_before_the_product_in_it",
             t_a_new_category_reaches_the_pos_before_the_product_in_it},
            {"a_lost_category_add_is_bound_by_name_and_not_made_twice",
             t_a_lost_category_add_is_bound_by_name_and_not_made_twice},
            {"a_failing_group_list_holds_back_category_pushes_only",
             t_a_failing_group_list_holds_back_category_pushes_only})
