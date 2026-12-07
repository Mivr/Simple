#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { CATEGORY_KEY = 1, LOCAL_ITEM_KEY = 2, LOCAL_ITEM_CHANGE = 9, NOTE_MISSING = 0xFF };

static icash_sync_sync image;
static icash_started chosen;
static icash_arg picked;

static uint16_t op_now(void) {
    icash_sync_world world = {.money = bench_money(), .venue = icash_sync_bench_venue()};
    icash_sync_clock clock = {.now_utc = BENCH_EVENING, .step_s = 1};
    memset(&chosen, 0, sizeof chosen);
    if (!icash_sync_pick(&image, &world, &clock, &chosen)) return ICASH_SYNC_OPERATION_NONE;
    memcpy(&picked, chosen.arg, sizeof picked);
    return chosen.operation;
}

static bool quiet_after_a_pull(void) {
    if (!bench_reset() || !bench_quiet()) return false;
    image = *bench_sync();
    return true;
}

static bool want_of_tick(outcall_want *want) {
    if (!bench_preset(&image) || bench_tick_deliver(0) != EVTEST_OK) return false;
    return bench_output(ICASH_OUTCALL_WANT, want, sizeof *want);
}

static void t_the_phases_and_the_group_page_limit(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_SYNC_PHASE_GROUPS, 0);
    CHECK_EQ_U64(test, ICASH_SYNC_PHASE_ITEMS, 1);
    CHECK_EQ_U64(test, ICASH_SYNC_GROUP_PAGES_MAX, 2);
    CHECK_EQ_U64(test, ICASH_SYNC_PULL_PAGES_MAX, 8);
}

static void t_the_first_tick_from_a_zeroed_slice_asks_for_the_group_list(ctest_t *test) {
    outcall_want want;
    icash_arg arg;
    CHECK(test, bench_reset());
    image = *bench_sync();
    image.sort_off = 1;
    CHECK(test, want_of_tick(&want));
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, want.operation, ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, want.budget_ms, ICASH_SYNC_BUDGET_LIST_MS);
    CHECK_EQ_U64(test, arg.offset, 0);
    CHECK_EQ_U64(test, arg.prev_id, 0);
    CHECK_EQ_U64(test, arg.count, 0);
    CHECK_EQ_U64(test, arg.flags, 0);
    CHECK_EQ_U64(test, arg.group, 0);
}

static void t_a_running_group_list_continues_with_its_cursor(ctest_t *test) {
    CHECK(test, bench_reset());
    image = *bench_sync();
    image.pull_active = 1;
    image.pull_phase = ICASH_SYNC_PHASE_GROUPS;
    image.pull_offset = 100;
    image.pull_prev = 77;
    image.pull_count = 98;
    image.pull_unsorted = 1;
    image.sort_off = 1;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, picked.offset, 100);
    CHECK_EQ_U64(test, picked.prev_id, 77);
    CHECK_EQ_U64(test, picked.count, 98);
    CHECK_EQ_U64(test, picked.flags, ICASH_ARG_UNSORTED);
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, picked.flags, ICASH_ARG_SORT_OFF | ICASH_ARG_UNSORTED);
}

static void t_a_category_add_goes_before_product_pushes_after_a_list(ctest_t *test) {
    CHECK(test, quiet_after_a_pull() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials"));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_ADD);
    image.groups_listed = 1;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(test, picked.item_id, BENCH_CATEGORY_CHANGE);
    CHECK_EQ_U64(test, picked.rev, 1);
    CHECK_EQ_U64(test, picked.group, 0);
    image.groups_before_push = 1;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_ADD);
    image.groups_before_push = 0;
    image.pull_active = 1;
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_ITEMS);
    image.pull_phase = ICASH_SYNC_PHASE_GROUPS;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_GROUPS);
}

static void t_a_product_for_a_new_category_waits_for_the_category(ctest_t *test) {
    CHECK(test, quiet_after_a_pull());
    CHECK(test, bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials"));
    CHECK(test, bench_pos_add_into(LOCAL_ITEM_CHANGE, LOCAL_ITEM_KEY, POS_GROUP_LOCAL + CATEGORY_KEY));
    CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
    image.groups_listed = 1;
    CHECK_EQ_U64(test, op_now(), ICASH_OP_GROUP_ADD);
    CHECK_EQ_U64(test, picked.item_id, BENCH_CATEGORY_CHANGE);
}

static void t_a_category_update_carries_the_outside_id_and_write_deadline(ctest_t *test) {
    outcall_want want;
    icash_arg arg;
    CHECK(test, quiet_after_a_pull() && bench_pos_group(BENCH_GROUP, "Invented Beers", POS_CATEGORY_FLAG_LISTED));
    CHECK(test, bench_pos_category_update(BENCH_CATEGORY_CHANGE, 3, BENCH_GROUP, "Invented Ales"));
    image.groups_listed = 1;
    CHECK(test, want_of_tick(&want));
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, want.operation, ICASH_OP_GROUP_UPDATE);
    CHECK_EQ_U64(test, want.budget_ms, ICASH_SYNC_BUDGET_MS);
    CHECK_EQ_U64(test, arg.item_id, BENCH_CATEGORY_CHANGE);
    CHECK_EQ_U64(test, arg.rev, 3);
    CHECK_EQ_U64(test, arg.group, BENCH_GROUP);
}

static void t_an_update_that_cannot_be_sent_is_not_picked(ctest_t *test) {
    uint8_t flags = POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_EXTRAS;
    CHECK(test, quiet_after_a_pull() && bench_pos_group(BENCH_GROUP, "Invented Beers", flags));
    CHECK(test, bench_pos_category_update(BENCH_CATEGORY_CHANGE, 1, BENCH_GROUP, "Invented Lagers"));
    image.groups_listed = 1;
    CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
}

static uint8_t note_for_refused_build(uint16_t operation, uint32_t item, uint32_t rev, uint32_t group) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    outcall_done answer;
    icash_ended ended;
    arg.item_id = item;
    arg.rev = rev;
    arg.group = group;
    image = *bench_sync();
    image.operation = ICASH_SYNC_OPERATION_NONE;
    if (!bench_preset(&image) || !bench_in_flight(operation, &arg)) return NOTE_MISSING;
    answer = icash_sync_bench_outcall_done(OUTCALL_OUTCOME_REFUSED, NULL);
    if (bench_deliver(ICASH_OUTCALL_DONE, &answer, sizeof answer, false) != EVTEST_OK) return NOTE_MISSING;
    if (icash_sync_bench_outputs() != 1 || !bench_output(ICASH_ENDED, &ended, sizeof ended)) return NOTE_MISSING;
    return ended.note;
}

static void t_a_refused_category_build_is_stale_once_it_moved_on(ctest_t *test) {
    const uint32_t change = BENCH_CATEGORY_CHANGE, added = BENCH_CATEGORY_CHANGE + 1u;
    CHECK(test, bench_reset() && bench_pos_group(BENCH_GROUP, "Invented Beers", POS_CATEGORY_FLAG_LISTED));
    CHECK(test, bench_pos_category_update(change, 2, BENCH_GROUP, "Invented Lagers"));
    CHECK(test, bench_pos_category_add(added, 1, CATEGORY_KEY, "Invented Specials"));
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_UPDATE, change, 2, BENCH_GROUP), ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_ADD, added, 1, 0), ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_UPDATE, change, 1, BENCH_GROUP), ICASH_NOTE_STALE);
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_UPDATE, change, 2, BENCH_GROUP + 1u), ICASH_NOTE_STALE);
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_ADD, change, 2, 0), ICASH_NOTE_STALE);
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_UPDATE, 99, 1, BENCH_GROUP), ICASH_NOTE_STALE);
    CHECK(test, bench_pos_group(BENCH_GROUP, "Invented Beers", POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_EXTRAS));
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_UPDATE, change, 2, BENCH_GROUP), ICASH_NOTE_STALE);
    CHECK(test, bench_pos_category_failed(added, 1));
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_GROUP_ADD, added, 1, 0), ICASH_NOTE_STALE);
}

static void t_a_refused_build_of_a_product_for_a_new_category_is_stale(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials"));
    CHECK(test, bench_pos_add_into(LOCAL_ITEM_CHANGE, LOCAL_ITEM_KEY, POS_GROUP_LOCAL + CATEGORY_KEY));
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_ADD, LOCAL_ITEM_CHANGE, 1, 0), ICASH_NOTE_STALE);
    CHECK(test, bench_pos_add_into(LOCAL_ITEM_CHANGE + 1u, LOCAL_ITEM_KEY + 1u, 0));
    CHECK_EQ_U64(test, note_for_refused_build(ICASH_OP_ADD, LOCAL_ITEM_CHANGE + 1u, 1, 0), ICASH_NOTE_NOT_CONFIGURED);
}

CTEST_SUITE("icash_sync_group_pick",
            {"the_phases_and_the_group_page_limit", t_the_phases_and_the_group_page_limit},
            {"the_first_tick_from_a_zeroed_slice_asks_for_the_group_list",
             t_the_first_tick_from_a_zeroed_slice_asks_for_the_group_list},
            {"a_running_group_list_continues_with_its_cursor", t_a_running_group_list_continues_with_its_cursor},
            {"a_category_add_goes_before_product_pushes_after_a_list",
             t_a_category_add_goes_before_product_pushes_after_a_list},
            {"a_product_for_a_new_category_waits_for_the_category",
             t_a_product_for_a_new_category_waits_for_the_category},
            {"a_category_update_carries_the_outside_id_and_write_deadline",
             t_a_category_update_carries_the_outside_id_and_write_deadline},
            {"an_update_that_cannot_be_sent_is_not_picked", t_an_update_that_cannot_be_sent_is_not_picked},
            {"a_refused_category_build_is_stale_once_it_moved_on", t_a_refused_category_build_is_stale_once_it_moved_on},
            {"a_refused_build_of_a_product_for_a_new_category_is_stale",
             t_a_refused_build_of_a_product_for_a_new_category_is_stale})
