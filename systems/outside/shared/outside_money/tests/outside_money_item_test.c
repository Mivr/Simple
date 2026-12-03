#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static outside_money_money image;

static const outside_money_money *state(void) {
    return outside_money_bench_state();
}

static bool change(uint32_t number, uint32_t key, uint8_t kind) {
    pos_change_set made = outside_money_bench_change(number, key, kind, BENCH_HOT);
    return outside_money_bench_change_set(&made);
}

static bool pulled_with_update(void) {
    pos_item_set item = outside_money_bench_item(6, 60, "INV-6");
    return outside_money_bench_open() && outside_money_bench_item_set(&item) && change(1, 6, POS_CHANGE_UPDATE);
}

static bool full_of_pulled_items(void) {
    if (!outside_money_bench_open()) return false;
    image = *state();
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        image.pos.items[slot] = (outside_money_item){.key = slot + 1u, .pos_id = slot + 100u, .flags = POS_FLAG_PULLED};
    }
    image.pos.n_items = POS_ITEMS_CAP;
    return outside_money_bench_preset(&image) == EVTEST_OK;
}

static void t_a_pulled_item_gives_change_get_its_pos_id_and_inv(ctest_t *test) {
    outside_money_change_info info;
    CHECK(test, pulled_with_update());
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, info.pos_id, 60);
    CHECK(test, outside_money_bench_is(info.inv, "INV-6"));
    CHECK_EQ_U64(test, state()->pos.items[0].flags, POS_FLAG_PULLED);
}

static void t_a_done_update_of_a_pulled_item_leaves_the_waiting_list(ctest_t *test) {
    outside_money_change_info info;
    CHECK(test, pulled_with_update());
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 1);
    CHECK(test, outside_money_bench_applied(1, 6, 61, POS_APPLIED_DONE));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 0);
    CHECK(test, !outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, state()->pos.items[0].pos_id, 61);
    CHECK_EQ_U64(test, state()->pos.n_changes, 0);
}

static void t_an_item_set_makes_a_local_item_pulled_and_keeps_a_cut_name(ctest_t *test) {
    pos_item_set item = outside_money_bench_item(5, 50, "INV-5");
    CHECK(test, outside_money_bench_open() && change(1, 5, POS_CHANGE_ADD));
    image = *state();
    image.pos.items[0].flags = POS_FLAG_LOCAL | POS_FLAG_NAME_CUT;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    item.flags = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT | POS_FLAG_OUTSIDE | POS_FLAG_LOCAL | POS_FLAG_GONE;
    CHECK(test, outside_money_bench_item_set(&item));
    CHECK_EQ_U64(test, state()->pos.items[0].flags, POS_FLAG_NAME_CUT | POS_FLAG_PULLED | POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT);
    CHECK_EQ_U64(test, state()->pos.n_items, 1);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 1);
}

static void t_a_deleted_item_set_frees_its_change_and_keeps_the_item(ctest_t *test) {
    pos_item_set item = outside_money_bench_item(6, 62, "INV-6");
    item.status = POS_STATUS_DELETED;
    CHECK(test, pulled_with_update() && outside_money_bench_item_set(&item));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 0);
    CHECK_EQ_U64(test, state()->pos.n_changes, 0);
    CHECK_EQ_U64(test, state()->pos.items[0].pos_id, 62);
}

static void t_a_gone_item_frees_its_change_and_is_marked_gone(ctest_t *test) {
    CHECK(test, pulled_with_update() && change(2, 7, POS_CHANGE_ADD));
    CHECK(test, outside_money_bench_item_drop(OUTSIDE_FOREIGN_POS_ITEM_GONE, 6));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 2);
    CHECK_EQ_U64(test, state()->pos.items[0].flags, POS_FLAG_PULLED | POS_FLAG_GONE);
    CHECK_EQ_U64(test, state()->pos.n_items, 2);
}

static void t_a_dropped_item_frees_its_change_and_its_slot(ctest_t *test) {
    CHECK(test, pulled_with_update() && change(2, 7, POS_CHANGE_ADD));
    CHECK(test, outside_money_bench_item_drop(OUTSIDE_FOREIGN_POS_ITEM_DROPPED, 6));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 2);
    CHECK_EQ_U64(test, state()->pos.items[0].key, 0);
    CHECK_EQ_U64(test, state()->pos.n_items, 1);
    CHECK_EQ_U64(test, state()->pos.n_changes, 1);
}

static void t_gone_or_dropped_for_an_unknown_item_changes_nothing(ctest_t *test) {
    CHECK(test, pulled_with_update());
    image = *state();
    CHECK(test, outside_money_bench_item_drop(OUTSIDE_FOREIGN_POS_ITEM_GONE, 9));
    CHECK(test, outside_money_bench_item_drop(OUTSIDE_FOREIGN_POS_ITEM_DROPPED, 9));
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_POS_ITEM_GONE, &(pos_key){0});
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_POS_ITEM_DROPPED, &(pos_key){0});
    CHECK_EQ_MEM(test, state(), sizeof image, &image, sizeof image);
}

static void t_an_item_set_out_of_range_is_counted_unapplied(ctest_t *test) {
    pos_item_set groups = outside_money_bench_item(6, 60, "A"), status = groups, forbid = groups, bare = groups;
    groups.n_groups = POS_ITEM_GROUPS + 1u;
    status.status = POS_STATUS_DELETED + 1u;
    forbid.forbid = 2;
    bare.key = 0;
    CHECK(test, outside_money_bench_open());
    outside_money_money *direct = outside_money_bench_state_to_change();
    outside_money_bench_fold_direct(direct, OUTSIDE_FOREIGN_POS_ITEM_SET, &groups);
    outside_money_bench_fold_direct(direct, OUTSIDE_FOREIGN_POS_ITEM_SET, &status);
    outside_money_bench_fold_direct(direct, OUTSIDE_FOREIGN_POS_ITEM_SET, &forbid);
    outside_money_bench_fold_direct(direct, OUTSIDE_FOREIGN_POS_ITEM_SET, &bare);
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 3);
    CHECK_EQ_U64(test, state()->pos.n_items, 0);
    CHECK_EQ_U64(test, state()->pos.items[0].key, 0);
}

static void t_the_513th_item_is_counted_unapplied(ctest_t *test) {
    CHECK(test, full_of_pulled_items());
    CHECK(test, outside_money_bench_pulled(POS_ITEMS_CAP + 1u, 7));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 1);
    CHECK(test, outside_money_bench_pulled(1, 7));
    CHECK_EQ_U64(test, state()->pos.items[0].pos_id, 7);
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 1);
}

static void t_a_local_add_sees_every_pulled_item_for_room(ctest_t *test) {
    CHECK(test, full_of_pulled_items());
    CHECK(test, change(1, POS_ITEMS_CAP + 1u, POS_CHANGE_ADD));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 1);
    CHECK_EQ_U64(test, state()->pos.n_changes, 0);
    CHECK(test, change(2, 1, POS_CHANGE_ADD));
    CHECK_EQ_U64(test, state()->pos.n_changes, 1);
    CHECK_EQ_U64(test, state()->pos.items[0].flags, POS_FLAG_PULLED);
}

CTEST_SUITE("outside_money_item",
    {"a_pulled_item_gives_change_get_its_pos_id_and_inv", t_a_pulled_item_gives_change_get_its_pos_id_and_inv},
    {"a_done_update_of_a_pulled_item_leaves_the_waiting_list", t_a_done_update_of_a_pulled_item_leaves_the_waiting_list},
    {"an_item_set_makes_a_local_item_pulled_and_keeps_a_cut_name", t_an_item_set_makes_a_local_item_pulled_and_keeps_a_cut_name},
    {"a_deleted_item_set_frees_its_change_and_keeps_the_item", t_a_deleted_item_set_frees_its_change_and_keeps_the_item},
    {"a_gone_item_frees_its_change_and_is_marked_gone", t_a_gone_item_frees_its_change_and_is_marked_gone},
    {"a_dropped_item_frees_its_change_and_its_slot", t_a_dropped_item_frees_its_change_and_its_slot},
    {"gone_or_dropped_for_an_unknown_item_changes_nothing", t_gone_or_dropped_for_an_unknown_item_changes_nothing},
    {"an_item_set_out_of_range_is_counted_unapplied", t_an_item_set_out_of_range_is_counted_unapplied},
    {"the_513th_item_is_counted_unapplied", t_the_513th_item_is_counted_unapplied},
    {"a_local_add_sees_every_pulled_item_for_room", t_a_local_add_sees_every_pulled_item_for_room})
