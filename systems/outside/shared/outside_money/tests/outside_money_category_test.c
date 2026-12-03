#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static outside_money_money image;

static const outside_money_money *state(void) {
    return outside_money_bench_state();
}

static bool group_named(uint32_t slot, const char *name) {
    const char *stored = state()->pos.groups[slot].name;
    size_t length = strlen(name);
    return length <= POS_NAME_BYTES && memcmp(stored, name, length) == 0 && (length == POS_NAME_BYTES || stored[length] == 0);
}

static outside_money_push push_of(uint32_t change) {
    outside_money_push push;
    memset(&push, 0, sizeof push);
    (void)outside_money_category_push(state(), change, &push);
    return push;
}

static bool listed_menu(void) {
    return outside_money_bench_menu() && outside_money_bench_listed(BENCH_HOT, -4, 0) &&
           outside_money_bench_listed(BENCH_SOFT, 5, 0);
}

static bool update(uint32_t change, uint32_t group, const char *name, int order) {
    pos_category_change_set made = outside_money_bench_category(change, group, POS_CHANGE_UPDATE, name);
    if (order >= 0) made.mask = (uint8_t)(made.mask | POS_CATEGORY_FIELD_ORDER);
    made.order = (uint16_t)(order >= 0 ? order : 0);
    return outside_money_bench_category_set(&made);
}

static bool add_ordered(uint32_t change, const char *name, uint16_t order) {
    pos_category_change_set made = outside_money_bench_category(change, POS_GROUP_LOCAL + change, POS_CHANGE_ADD, name);
    made.mask = (uint8_t)(made.mask | POS_CATEGORY_FIELD_ORDER);
    made.order = order;
    return outside_money_bench_category_set(&made);
}

static void t_push_of_an_add_sends_the_name_and_the_order_only_when_given(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && listed_menu());
    CHECK(test, outside_money_bench_category_add(1, "Nuts") && add_ordered(2, "Cheese", 0));
    outside_money_push push = push_of(1);
    CHECK_EQ_U64(test, push.group, 0);
    CHECK_EQ_U64(test, push.kind, POS_CHANGE_ADD);
    CHECK(test, outside_money_bench_is(push.name, "Nuts"));
    CHECK(test, !push.send_order);
    CHECK(test, push.pushable);
    push = push_of(2);
    CHECK(test, push.send_order);
    CHECK_EQ_I64(test, push.order, 0);
    CHECK_EQ_U64(test, push.rev, 1);
    CHECK_EQ_U64(test, push.state, POS_STATE_WAITING);
}

static void t_push_of_an_update_sends_back_every_value(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && listed_menu());
    CHECK(test, update(1, BENCH_HOT, "Warm", -1) && update(2, BENCH_SOFT, "", 2));
    outside_money_push push = push_of(1);
    CHECK_EQ_U64(test, push.group, BENCH_HOT);
    CHECK(test, outside_money_bench_is(push.name, "Warm"));
    CHECK_EQ_I64(test, push.order, -4);
    CHECK(test, push.send_order);
    CHECK(test, push.pushable);
    push = push_of(2);
    CHECK(test, outside_money_bench_is(push.name, "Soft"));
    CHECK_EQ_I64(test, push.order, 2);
    CHECK_EQ_U64(test, push.mask, POS_CATEGORY_FIELD_ORDER);
}

static void t_an_update_waits_until_its_group_is_listed(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, update(1, BENCH_HOT, "", 2));
    CHECK(test, !push_of(1).pushable);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 0);
    CHECK(test, outside_money_bench_listed(BENCH_HOT, 7, 0));
    CHECK(test, push_of(1).pushable);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 1);
}

static bool listed_update(void) {
    return outside_money_bench_open() && outside_money_bench_menu() && update(1, BENCH_HOT, "", 2) &&
           outside_money_bench_listed(BENCH_HOT, 7, 0);
}

static void t_an_update_with_extras_or_a_cut_name_is_not_pushable(ctest_t *test) {
    CHECK(test, listed_update());
    CHECK(test, outside_money_bench_listed(BENCH_HOT, 7, POS_CATEGORY_FLAG_EXTRAS));
    CHECK(test, !push_of(1).pushable);
    CHECK(test, outside_money_bench_listed(BENCH_HOT, 7, 0));
    CHECK(test, outside_money_bench_group_set(BENCH_HOT, "Hot drinks and every tea", POS_FLAG_NAME_CUT));
    CHECK(test, !push_of(1).pushable);
}

static void t_a_failed_update_is_not_pushable(ctest_t *test) {
    CHECK(test, listed_update());
    CHECK(test, outside_money_bench_failure(OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, 1, "x"));
    CHECK(test, !push_of(1).pushable);
    CHECK_EQ_U64(test, push_of(1).state, POS_STATE_FAILED);
}

static void t_next_waiting_skips_unpushable_changes_and_starts_after(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, update(1, BENCH_HOT, "", 2));
    CHECK(test, outside_money_bench_category_add(2, "Nuts") && outside_money_bench_category_add(3, "Cheese"));
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 2);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 2), 3);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 3), 0);
    CHECK(test, outside_money_bench_failure(OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, 2, "x"));
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 3);
}

static void t_change_counts_cover_waiting_and_failed_category_changes(ctest_t *test) {
    uint32_t waiting = 9, failed = 9;
    CHECK(test, outside_money_bench_open() && listed_menu());
    CHECK(test, outside_money_bench_category_add(1, "Nuts") && outside_money_bench_category_add(2, "Cheese"));
    CHECK(test, outside_money_bench_failure(OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, 1, "x"));
    outside_money_category_change_counts(state(), &waiting, &failed);
    CHECK_EQ_U64(test, waiting, 1);
    CHECK_EQ_U64(test, failed, 1);
    outside_money_change_counts(state(), &waiting, &failed);
    CHECK_EQ_U64(test, waiting + failed, 0);
    outside_money_category_change_counts(state(), NULL, NULL);
}

static void t_category_selectors_refuse_null_and_zero_inputs(ctest_t *test) {
    outside_money_push push;
    CHECK(test, outside_money_bench_open() && listed_menu());
    CHECK(test, outside_money_bench_category_add(1, "Nuts"));
    CHECK(test, !outside_money_category_push(NULL, 1, &push));
    CHECK(test, !outside_money_category_push(state(), 0, &push));
    CHECK(test, !outside_money_category_push(state(), 1, NULL));
    CHECK(test, !outside_money_category_push(state(), 2, &push));
    CHECK_EQ_U64(test, outside_money_category_next_waiting(NULL, 0), 0);
}

static void t_group_is_local_marks_the_local_range(ctest_t *test) {
    CHECK(test, outside_money_group_is_local(POS_GROUP_LOCAL));
    CHECK(test, outside_money_group_is_local(UINT32_MAX));
    CHECK(test, !outside_money_group_is_local(0x7FFFFFFFu));
}

static void t_a_done_add_takes_the_outside_id_and_frees_the_change(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, add_ordered(1, "Nuts", 12));
    CHECK(test, outside_money_bench_category_result(1, POS_GROUP_LOCAL + 1u, BENCH_NEW_GROUP, POS_APPLIED_DONE));
    CHECK_EQ_U64(test, state()->pos.groups[2].group, BENCH_NEW_GROUP);
    CHECK(test, group_named(2, "Nuts"));
    CHECK_EQ_I64(test, state()->pos.categories[2].order, 12);
    CHECK_EQ_U64(test, state()->pos.categories[2].change, 0);
    CHECK_EQ_U64(test, state()->pos.categories[2].flags, 0);
    CHECK_EQ_U64(test, state()->pos.n_groups, 3);
}

static void t_a_done_fact_for_another_group_or_a_taken_id_changes_nothing(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, outside_money_bench_category_add(1, "Nuts"));
    image = *state();
    CHECK(test, outside_money_bench_category_result(1, BENCH_HOT, BENCH_NEW_GROUP, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_category_result(1, POS_GROUP_LOCAL + 1u, BENCH_SOFT, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_category_result(1, POS_GROUP_LOCAL + 1u, 0, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_category_result(1, POS_GROUP_LOCAL + 1u, POS_GROUP_LOCAL + 7u, POS_APPLIED_DONE));
    CHECK(test, outside_money_bench_category_result(2, POS_GROUP_LOCAL + 1u, BENCH_NEW_GROUP, POS_APPLIED_DONE));
    CHECK_EQ_MEM(test, state(), sizeof image, &image, sizeof image);
}

static void t_a_done_update_renames_the_group_and_sets_the_order(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && listed_menu());
    CHECK(test, outside_money_bench_group_set(BENCH_HOT, "Hot drinks and every tea", POS_FLAG_NAME_CUT));
    CHECK(test, update(1, BENCH_HOT, "Warm", 9));
    CHECK(test, outside_money_bench_category_result(1, BENCH_HOT, 0, POS_APPLIED_DONE));
    CHECK(test, group_named(0, "Warm"));
    CHECK_EQ_U64(test, state()->pos.groups[0].flags, 0);
    CHECK_EQ_I64(test, state()->pos.categories[0].order, 9);
    CHECK_EQ_U64(test, state()->pos.categories[0].flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(test, outside_money_category_next_waiting(state(), 0), 0);
}

static void t_gone_and_dropped_categories_free_their_changes(ctest_t *test) {
    CHECK(test, outside_money_bench_open() && listed_menu());
    CHECK(test, update(1, BENCH_HOT, "Warm", -1) && update(2, BENCH_SOFT, "Cool", -1));
    CHECK(test, outside_money_bench_group_drop(OUTSIDE_FOREIGN_POS_CATEGORY_GONE, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.categories[0].change, 0);
    CHECK_EQ_U64(test, state()->pos.categories[0].flags, POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    CHECK(test, outside_money_bench_group_drop(OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, BENCH_SOFT));
    CHECK_EQ_U64(test, state()->pos.groups[1].group, 0);
    CHECK_EQ_U64(test, state()->pos.categories[1].change, 0);
    CHECK_EQ_U64(test, state()->pos.n_groups, 1);
    CHECK(test, outside_money_bench_group_drop(OUTSIDE_FOREIGN_POS_GROUP_DROPPED, BENCH_HOT));
    CHECK_EQ_U64(test, state()->pos.categories[0].flags, 0);
    CHECK_EQ_U64(test, state()->pos.n_groups, 0);
    CHECK(test, outside_money_bench_listed(BENCH_HOT, 1, 0));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 1);
}

static void t_a_change_for_an_unknown_or_bare_local_group_is_counted_unapplied(ctest_t *test) {
    pos_category_change_set bare = outside_money_bench_category(2, POS_GROUP_LOCAL, POS_CHANGE_ADD, "Bare");
    CHECK(test, outside_money_bench_open() && outside_money_bench_menu());
    CHECK(test, update(1, BENCH_NEW_GROUP, "Warm", -1));
    CHECK(test, outside_money_bench_category_set(&bare));
    bare.group = BENCH_NEW_GROUP;
    CHECK(test, outside_money_bench_category_set(&bare));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 3);
    CHECK_EQ_U64(test, state()->pos.n_groups, 2);
}

static void t_the_65th_group_is_counted_unapplied(ctest_t *test) {
    CHECK(test, outside_money_bench_open());
    image = *state();
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) image.pos.groups[slot].group = 100u + slot;
    image.pos.n_groups = POS_GROUPS_CAP;
    CHECK_EQ_I64(test, outside_money_bench_preset(&image), EVTEST_OK);
    CHECK(test, outside_money_bench_group_set(BENCH_HOT, "Hot", 0));
    CHECK(test, outside_money_bench_category_add(1, "Nuts"));
    CHECK_EQ_U64(test, state()->pos.n_unapplied, 2);
    CHECK(test, outside_money_bench_group_set(100, "Renamed", 0));
    CHECK(test, group_named(0, "Renamed"));
    CHECK_EQ_U64(test, state()->pos.n_groups, POS_GROUPS_CAP);
}

CTEST_SUITE("outside_money_category",
    {"push_of_an_add_sends_the_name_and_the_order_only_when_given", t_push_of_an_add_sends_the_name_and_the_order_only_when_given},
    {"push_of_an_update_sends_back_every_value", t_push_of_an_update_sends_back_every_value},
    {"an_update_waits_until_its_group_is_listed", t_an_update_waits_until_its_group_is_listed},
    {"an_update_with_extras_or_a_cut_name_is_not_pushable", t_an_update_with_extras_or_a_cut_name_is_not_pushable},
    {"a_failed_update_is_not_pushable", t_a_failed_update_is_not_pushable},
    {"next_waiting_skips_unpushable_changes_and_starts_after", t_next_waiting_skips_unpushable_changes_and_starts_after},
    {"change_counts_cover_waiting_and_failed_category_changes", t_change_counts_cover_waiting_and_failed_category_changes},
    {"category_selectors_refuse_null_and_zero_inputs", t_category_selectors_refuse_null_and_zero_inputs},
    {"group_is_local_marks_the_local_range", t_group_is_local_marks_the_local_range},
    {"a_done_add_takes_the_outside_id_and_frees_the_change", t_a_done_add_takes_the_outside_id_and_frees_the_change},
    {"a_done_fact_for_another_group_or_a_taken_id_changes_nothing", t_a_done_fact_for_another_group_or_a_taken_id_changes_nothing},
    {"a_done_update_renames_the_group_and_sets_the_order", t_a_done_update_renames_the_group_and_sets_the_order},
    {"gone_and_dropped_categories_free_their_changes", t_gone_and_dropped_categories_free_their_changes},
    {"a_change_for_an_unknown_or_bare_local_group_is_counted_unapplied",
     t_a_change_for_an_unknown_or_bare_local_group_is_counted_unapplied},
    {"the_65th_group_is_counted_unapplied", t_the_65th_group_is_counted_unapplied})
