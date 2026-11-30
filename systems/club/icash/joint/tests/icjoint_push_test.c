#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    COLD_EXCHANGES = 125,
    PUSH_AT = IJ_NOW + 300,
    UPDATED_ITEM = 1003,
    RETIRED_ITEM = 1004,
    RESTORED_ITEM = 1008,
    REFUSED_ITEM = 1006,
    NEW_ITEM = 2001,
    ADD_PRICE = 990,
    ADD_GROUP = 3,
    NEW_PRICE = 777
};

static const char k_new_name[] = "Нов коктейл";
static const char k_renamed[] = "Ново име";

static bool cold_start(void) {
    if (!ij_open(IJ_CONFIG_FULL)) return false;
    ij_seed();
    return ij_ticks(IJ_NOW, PUSH_AT) == COLD_EXCHANGES;
}

static bool applied(ctest_t *t, uint32_t change, uint32_t pos_id) {
    pos_change_info_t info;
    pos_view_t view;
    CHECK(t, !ij_change_info(change, &info) || info.state != POS_STATE_WAITING);
    CHECK(t, pos_view(ij_catalog(), ij_key_of(pos_id), &view));
    CHECK_EQ_U64(t, view.sync, POS_SYNC_ON_POS);
    CHECK_EQ_U64(t, view.last, POS_LAST_APPLIED);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_items_not_on_pos(), 0);
    CHECK(t, ij_quiet());
    return view.sync == POS_SYNC_ON_POS;
}

static bool pushed_then_pulled(ctest_t *t, uint32_t change, ij_method_t method) {
    CHECK(t, change != 0);
    CHECK_EQ_U64(t, ij_tick(PUSH_AT), 1);
    CHECK_EQ_U64(t, ij_pos.served[method], 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, ij_tick(PUSH_AT + 1), 1);
    CHECK_EQ_U64(t, ij_tick(PUSH_AT + 2), 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 2);
    CHECK_EQ_U64(t, ij_pos.writes, 1);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 3);
    return ij_pos.writes == 1;
}

static void t_an_add_is_pushed_and_confirmed(ctest_t *t) {
    ij_item_t *item;
    uint32_t change;
    CHECK(t, cold_start());
    change = ij_request_add(k_new_name, ADD_PRICE, ADD_GROUP);
    CHECK(t, pushed_then_pulled(t, change, IJ_M_ADD));
    item = ij_item_of(NEW_ITEM);
    CHECK(t, item != NULL);
    CHECK_EQ_STR(t, item->name, k_new_name);
    CHECK_EQ_STR(t, item->inv, "CLUB-61");
    CHECK_EQ_I64(t, item->price_cents, ADD_PRICE);
    CHECK_EQ_U64(t, item->groups[0], ADD_GROUP);
    CHECK_EQ_U64(t, item->tax_group, 1);
    CHECK(t, applied(t, change, NEW_ITEM));
}

static void t_an_update_is_pushed_and_confirmed(ctest_t *t) {
    uint32_t change;
    CHECK(t, cold_start());
    change = ij_request_change(UPDATED_ITEM, POS_FIELD_NAME | POS_FIELD_PRICE, NEW_PRICE, 0, k_renamed);
    CHECK(t, pushed_then_pulled(t, change, IJ_M_UPDATE));
    CHECK_EQ_STR(t, ij_item_of(UPDATED_ITEM)->name, k_renamed);
    CHECK_EQ_I64(t, ij_item_of(UPDATED_ITEM)->price_cents, NEW_PRICE);
    CHECK(t, applied(t, change, UPDATED_ITEM));
}

static void t_a_retire_is_pushed_and_confirmed(ctest_t *t) {
    pos_view_t view;
    uint32_t change;
    CHECK(t, cold_start());
    change = ij_request_change(RETIRED_ITEM, POS_FIELD_SALES, 0, 1, NULL);
    CHECK(t, pushed_then_pulled(t, change, IJ_M_UPDATE));
    CHECK_EQ_U64(t, ij_item_of(RETIRED_ITEM)->forbid, 1);
    CHECK(t, applied(t, change, RETIRED_ITEM));
    CHECK(t, pos_view(ij_catalog(), ij_key_of(RETIRED_ITEM), &view));
    CHECK_EQ_U64(t, view.sale, POS_SALE_RETIRED);
}

static void t_a_restore_is_pushed_and_confirmed(ctest_t *t) {
    pos_view_t view;
    uint32_t change;
    CHECK(t, cold_start());
    CHECK_EQ_U64(t, ij_item_of(RESTORED_ITEM)->forbid, 1);
    change = ij_request_change(RESTORED_ITEM, POS_FIELD_SALES, 0, 0, NULL);
    CHECK(t, pushed_then_pulled(t, change, IJ_M_UPDATE));
    CHECK_EQ_U64(t, ij_item_of(RESTORED_ITEM)->forbid, 0);
    CHECK(t, applied(t, change, RESTORED_ITEM));
    CHECK(t, pos_view(ij_catalog(), ij_key_of(RESTORED_ITEM), &view));
    CHECK_EQ_U64(t, view.sale, POS_SALE_ON);
}

static void t_a_refused_change_ends_failed_with_the_pos_reason(ctest_t *t) {
    pos_change_info_t info;
    uint32_t change;
    CHECK(t, cold_start());
    change = ij_request_change(REFUSED_ITEM, POS_FIELD_PRICE, NEW_PRICE, 0, NULL);
    ij_pos.fault = IJ_FAULT_REFUSE;
    ij_pos.fault_method = IJ_M_UPDATE;
    ij_pos.fault_times = 1;
    CHECK_EQ_U64(t, ij_tick(PUSH_AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_REFUSED);
    CHECK(t, ij_change_info(change, &info));
    CHECK_EQ_U64(t, info.state, POS_STATE_FAILED);
    CHECK(t, core_str_eq(info.reason, core_str_from_cstr("Артикул с това име вече съществува")));
    CHECK_EQ_U64(t, ij_tick(PUSH_AT + 1), 1);
    CHECK_EQ_U64(t, ij_tick(PUSH_AT + 2), 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 2);
    CHECK_EQ_U64(t, ij_ticks(PUSH_AT + 3, PUSH_AT + 60), 0);
    CHECK_EQ_U64(t, ij_pos.writes, 0);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 3);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_items_not_on_pos(), 1);
    CHECK(t, ij_quiet());
}

static void t_a_lost_answer_to_an_add_does_not_add_twice(ctest_t *t) {
    uint32_t change;
    CHECK(t, cold_start());
    change = ij_request_add(k_new_name, ADD_PRICE, ADD_GROUP);
    ij_pos.fault = IJ_FAULT_LOST;
    ij_pos.fault_method = IJ_M_ADD;
    ij_pos.fault_times = 1;
    CHECK_EQ_U64(t, ij_tick(PUSH_AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, ij_pos.n_items, IJ_ITEMS + 1);
    CHECK_EQ_U64(t, ij_ticks(PUSH_AT + 1, PUSH_AT + 60), 0);
    CHECK_EQ_U64(t, ij_ticks(PUSH_AT + 60, PUSH_AT + 70), 5);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ADD], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_UPDATE], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 3);
    CHECK_EQ_U64(t, ij_pos.n_items, IJ_ITEMS + 1);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 6);
    CHECK(t, applied(t, change, NEW_ITEM));
}

CTEST_SUITE("icjoint_push", {"an_add_is_pushed_and_confirmed", t_an_add_is_pushed_and_confirmed},
            {"an_update_is_pushed_and_confirmed", t_an_update_is_pushed_and_confirmed},
            {"a_retire_is_pushed_and_confirmed", t_a_retire_is_pushed_and_confirmed},
            {"a_restore_is_pushed_and_confirmed", t_a_restore_is_pushed_and_confirmed},
            {"a_refused_change_ends_failed_with_the_pos_reason", t_a_refused_change_ends_failed_with_the_pos_reason},
            {"a_lost_answer_to_an_add_does_not_add_twice", t_a_lost_answer_to_an_add_does_not_add_twice})
