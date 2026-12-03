#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static outside_money_money image;

static bool change(uint32_t number, uint32_t key, uint8_t kind, uint32_t group) {
    pos_change_set made = outside_money_bench_change(number, key, kind, group);
    return outside_money_bench_change_set(&made);
}

static const outside_money_money *state(void) {
    return outside_money_bench_state();
}

static bool pulled_menu(void) {
    return outside_money_bench_open() && outside_money_bench_menu() && outside_money_bench_pulled(6, 60) &&
           outside_money_bench_pulled(7, 70) && outside_money_bench_pulled(8, 80);
}

static bool four_changes(void) {
    return change(1, 5, POS_CHANGE_ADD, BENCH_HOT) && change(2, 6, POS_CHANGE_UPDATE, BENCH_SOFT) &&
           change(3, 7, POS_CHANGE_UPDATE, POS_GROUP_LOCAL + 1u) && change(4, 8, POS_CHANGE_UPDATE, BENCH_HOT);
}

static void t_next_waiting_as_pos_next_waiting(ctest_t *test) {
    CHECK(test, pulled_menu() && four_changes());
    CHECK(test, outside_money_bench_failure(OUTSIDE_FOREIGN_POS_CHANGE_FAILED, 4, "x"));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 1);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 1), 2);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 2), 0);
    CHECK(test, outside_money_bench_applied(1, 5, 900, POS_APPLIED_DONE));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 2);
    CHECK(test, outside_money_bench_applied(2, 6, 60, POS_APPLIED_DONE));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 0);
    CHECK(test, change(4, 8, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 2), 4);
}

static void t_next_waiting_takes_the_lowest_number_whatever_the_slot(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, change(9, 3, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK(test, change(7, 4, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK(test, change(8, 5, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 7);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 7), 8);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 8), 9);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 9), 0);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), UINT32_MAX), 0);
}

static void t_product_pushes_wait_for_their_local_category(ctest_t *test) {
    outside_money_change_info info;
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, outside_money_bench_category_add(1, "Nuts"));
    CHECK(test, change(1, 2, POS_CHANGE_UPDATE, POS_GROUP_LOCAL + 1u));
    CHECK(test, change(2, 1, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 2);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 1);
    CHECK(test, outside_money_bench_category_result(1, POS_GROUP_LOCAL + 1u, BENCH_NEW_GROUP, POS_APPLIED_DONE));
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 1);
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, info.group, BENCH_NEW_GROUP);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 0);
}

static void t_change_get_gives_the_pos_id_and_inv_of_a_local_add(ctest_t *test) {
    outside_money_change_info info;
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, change(1, 5, POS_CHANGE_ADD, BENCH_HOT) && outside_money_bench_change_named(1, "Tea"));
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, info.key, 5);
    CHECK_EQ_U64(test, info.pos_id, 0);
    CHECK(test, outside_money_bench_is(info.inv, "CLUB-5"));
    CHECK(test, outside_money_bench_is(info.name, "Tea"));
    CHECK_EQ_U64(test, info.kind, POS_CHANGE_ADD);
    CHECK_EQ_I64(test, info.price_cents, 450);
    CHECK_EQ_U64(test, info.tax_group, 2);
    CHECK(test, outside_money_bench_applied(1, 5, 77, POS_APPLIED_STILL_WAITING));
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, info.pos_id, 77);
    CHECK_EQ_U64(test, info.kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, info.state, POS_STATE_WAITING);
}

static void t_change_get_without_an_item_gives_no_pos_id(ctest_t *test) {
    outside_money_change_info info;
    pos_change_set made = outside_money_bench_change(3, 40, POS_CHANGE_UPDATE, BENCH_HOT);
    CHECK(test, outside_money_bench_open());
    CHECK(test, outside_money_bench_change_set(&made) && outside_money_bench_change_named(3, "Ignored"));
    CHECK(test, outside_money_change_get(state(), 3, &info));
    CHECK_EQ_U64(test, info.pos_id, 0);
    CHECK_EQ_U64(test, info.inv.len, 0);
    CHECK_EQ_U64(test, info.name.len, 0);
    CHECK(test, !outside_money_change_get(state(), 0, &info));
    CHECK(test, !outside_money_change_get(state(), 4, &info));
    CHECK(test, !outside_money_change_get(state(), 3, NULL));
    CHECK_EQ_U64(test, state()->pos.n_items, 0);
}

static void t_a_failure_is_kept_with_its_reason_until_the_change_is_set_again(ctest_t *test) {
    outside_money_change_info info;
    uint32_t waiting = 0, failed = 0;
    CHECK(test, outside_money_bench_open() && change(1, 5, POS_CHANGE_ADD, BENCH_HOT));
    CHECK(test, outside_money_bench_failure(OUTSIDE_FOREIGN_POS_CHANGE_FAILED, 1, "Name taken"));
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK(test, outside_money_bench_is(info.reason, "Name taken"));
    outside_money_change_counts(state(), &waiting, &failed);
    CHECK_EQ_U64(test, waiting, 0);
    CHECK_EQ_U64(test, failed, 1);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 0);
    CHECK(test, change(1, 5, POS_CHANGE_ADD, BENCH_HOT));
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, info.reason.len, 0);
    outside_money_change_counts(state(), &waiting, NULL);
    CHECK_EQ_U64(test, waiting, 1);
    CHECK_EQ_U64(test, state()->pos.n_changes, 1);
    CHECK_EQ_U64(test, state()->pos.n_items, 1);
}

static void t_an_applied_change_is_freed_and_its_item_keeps_the_pos_id(ctest_t *test) {
    outside_money_change_info info;
    CHECK(test, outside_money_bench_open() && change(1, 5, POS_CHANGE_ADD, BENCH_HOT));
    CHECK(test, outside_money_bench_applied(1, 5, 900, POS_APPLIED_DONE));
    CHECK(test, !outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, state()->pos.n_changes, 0);
    CHECK(test, change(2, 5, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK(test, outside_money_change_get(state(), 2, &info));
    CHECK_EQ_U64(test, info.pos_id, 900);
    CHECK(test, outside_money_bench_is(info.inv, "CLUB-5"));
    CHECK_EQ_U64(test, state()->pos.items[0].flags, 0);
}

static void t_an_applied_fact_for_another_key_or_change_changes_nothing(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && change(1, 5, POS_CHANGE_ADD, BENCH_HOT) && change(2, 6, POS_CHANGE_ADD, BENCH_HOT));
    image = *state();
    CHECK(test, outside_money_bench_applied(1, 6, 900, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_applied(2, 5, 900, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_applied(0, 5, 900, POS_APPLIED_DONE));
    CHECK_EQ_MEM(test, state(), sizeof image, &image, sizeof image);
}

static void t_an_applied_fact_of_an_unknown_outcome_sets_only_the_pos_id(ctest_t *test) {
    outside_money_change_info info;
    CHECK(test, outside_money_bench_open() && change(1, 5, POS_CHANGE_ADD, BENCH_HOT));
    image = *state();
    image.pos.items[0].pos_id = 31;
    pos_change_applied applied = {.change = 1, .rev = 1, .key = 5, .pos_id = 31, .outcome = 3};
    outside_money_bench_fold_direct(outside_money_bench_state_to_change(), OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &applied);
    CHECK_EQ_MEM(test, state(), sizeof image, &image, sizeof image);
    CHECK(test, outside_money_change_get(state(), 1, &info));
    CHECK_EQ_U64(test, info.kind, POS_CHANGE_ADD);
}

static void t_a_change_with_no_number_or_no_key_is_ignored(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    CHECK(test, change(0, 5, POS_CHANGE_ADD, BENCH_HOT));
    CHECK(test, change(1, 0, POS_CHANGE_ADD, BENCH_HOT));
    CHECK(test, outside_money_bench_change_named(0, "x") && outside_money_bench_change_named(9, "x"));
    CHECK(test, outside_money_bench_failure(OUTSIDE_FOREIGN_POS_CHANGE_FAILED, 9, "x"));
    CHECK_EQ_MEM(test, state(), sizeof image, &image, sizeof image);
}

static void t_the_257th_change_is_counted_unapplied(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        image.pos.changes[slot] = (outside_money_change){.change = slot + 1u, .key = 1000u + slot, .kind = POS_CHANGE_UPDATE,
                                                         .state = POS_STATE_WAITING};
    }
    image.pos.n_changes = POS_CHANGES_CAP;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, change(POS_CHANGES_CAP + 1u, 9, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 1);
    CHECK(test, change(7, 9, POS_CHANGE_UPDATE, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.changes[6].key, 9);
    CHECK_EQ_U64(test, outside_money_next_waiting(state(), 0), 1);
}

static void t_a_local_add_with_every_item_held_is_counted_unapplied(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) image.pos.items[slot].key = slot + 1u;
    image.pos.n_items = POS_ITEMS_CAP;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, change(1, POS_ITEMS_CAP + 1u, POS_CHANGE_ADD, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 1);
    CHECK_EQ_U64(test, state()->pos.n_changes, 0);
    CHECK(test, change(1, 3, POS_CHANGE_ADD, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.n_changes, 1);
    CHECK_EQ_U64(test, state()->pos.n_items, POS_ITEMS_CAP);
}

CTEST_SUITE("outside_money_pos",
    {"next_waiting_as_pos_next_waiting", t_next_waiting_as_pos_next_waiting},
    {"next_waiting_takes_the_lowest_number_whatever_the_slot", t_next_waiting_takes_the_lowest_number_whatever_the_slot},
    {"product_pushes_wait_for_their_local_category", t_product_pushes_wait_for_their_local_category},
    {"change_get_gives_the_pos_id_and_inv_of_a_local_add", t_change_get_gives_the_pos_id_and_inv_of_a_local_add},
    {"change_get_without_an_item_gives_no_pos_id", t_change_get_without_an_item_gives_no_pos_id},
    {"a_failure_is_kept_with_its_reason_until_the_change_is_set_again",
     t_a_failure_is_kept_with_its_reason_until_the_change_is_set_again},
    {"an_applied_change_is_freed_and_its_item_keeps_the_pos_id", t_an_applied_change_is_freed_and_its_item_keeps_the_pos_id},
    {"an_applied_fact_for_another_key_or_change_changes_nothing", t_an_applied_fact_for_another_key_or_change_changes_nothing},
    {"an_applied_fact_of_an_unknown_outcome_sets_only_the_pos_id",
     t_an_applied_fact_of_an_unknown_outcome_sets_only_the_pos_id},
    {"a_change_with_no_number_or_no_key_is_ignored", t_a_change_with_no_number_or_no_key_is_ignored},
    {"the_257th_change_is_counted_unapplied", t_the_257th_change_is_counted_unapplied},
    {"a_local_add_with_every_item_held_is_counted_unapplied", t_a_local_add_with_every_item_held_is_counted_unapplied})
