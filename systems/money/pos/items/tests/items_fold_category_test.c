#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

enum { NEW_ID = 70, SNACKS = 60, STAND = 3 };

static const uint32_t FIRST_LOCAL = 0x80000001u;
static const uint32_t SECOND_LOCAL = 0x80000002u;

static items_menu before;

static bool fold_group(uint32_t group, const char *name) {
    pos_group set = {.group = group};
    bench_copy(set.name, sizeof set.name, name);
    return items_bench_fold(POS_GROUP_SET, &set, sizeof set);
}

static bool start(void) {
    return items_bench_open() && fold_group(BENCH_COCKTAILS, "Коктейли") && fold_group(BENCH_HOT, "Hot drinks");
}

static bool list(uint32_t group, int32_t order, uint8_t flags) {
    pos_category_set set = {.group = group, .order = order, .flags = flags};
    if ((flags & POS_CATEGORY_FLAG_EXTRAS) != 0) set.stand = STAND;
    if ((flags & POS_CATEGORY_FLAG_EXTRAS) != 0) bench_copy(set.stand_name, sizeof set.stand_name, "Бар 1");
    return items_bench_fold(POS_CATEGORY_SET, &set, sizeof set);
}

static bool change_of(uint32_t change, uint32_t group, uint8_t kind, uint8_t mask) {
    pos_category_change_set set = {.change = change, .rev = 1, .group = group, .kind = kind, .mask = mask};
    if ((mask & POS_CATEGORY_FIELD_ORDER) != 0) set.order = 4;
    if ((mask & POS_CATEGORY_FIELD_NAME) != 0) bench_copy(set.name, sizeof set.name, "Специални");
    return items_bench_fold(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

static bool applied(uint32_t change, uint32_t group, uint32_t pos_group, uint8_t outcome) {
    pos_category_applied fact = {.change = change, .rev = 1, .group = group, .pos_group = pos_group, .outcome = outcome};
    return items_bench_fold(POS_CATEGORY_APPLIED, &fact, sizeof fact);
}

static bool failed(uint32_t change, const char *reason) {
    pos_failure fact = {.change = change, .rev = 1};
    bench_copy(fact.reason, sizeof fact.reason, reason);
    return items_bench_fold(POS_CATEGORY_FAILED, &fact, sizeof fact);
}

static bool group_fact(uint16_t kind, uint32_t group) {
    pos_group_id fact = {.group = group};
    return items_bench_fold(kind, &fact, sizeof fact);
}

static const items_category_entry *entry_of(uint32_t group) {
    static const items_category_entry empty;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (items_bench_menu()->groups[slot].group == group) return &items_bench_menu()->categories.entries[slot];
    }
    return &empty;
}

static void t_category_set_lists_a_category_with_its_pos_values(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, list(BENCH_COCKTAILS, -3, POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT));
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->flags,
                 POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT);
    CHECK_EQ_I64(test, entry_of(BENCH_COCKTAILS)->order, -3);
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->stand, STAND);
    CHECK_EQ_STR(test, entry_of(BENCH_COCKTAILS)->stand_name, "Бар 1");
    CHECK(test, list(BENCH_COCKTAILS, 5, 0));
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->stand, 0);
}

static void t_category_set_clears_gone(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, list(BENCH_COCKTAILS, 3, 0));
    CHECK(test, group_fact(POS_CATEGORY_GONE, BENCH_COCKTAILS));
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->flags, POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    CHECK(test, list(BENCH_COCKTAILS, 3, 0));
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->flags, POS_CATEGORY_FLAG_LISTED);
}

static void t_category_set_for_an_unknown_group_counts_unapplied(ctest_t *test) {
    CHECK(test, start());
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK(test, list(SNACKS, 3, 0));
    before.n_unapplied = 1;
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

static void t_category_gone_marks_gone_and_frees_the_change(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, list(BENCH_COCKTAILS, 3, 0));
    CHECK(test, change_of(1, BENCH_COCKTAILS, POS_CHANGE_UPDATE, POS_CATEGORY_FIELDS_ALL));
    CHECK_EQ_U64(test, items_bench_menu()->categories.n_changes, 1);
    CHECK(test, group_fact(POS_CATEGORY_GONE, BENCH_COCKTAILS));
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->change, 0);
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->rev, 0);
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->mask, 0);
    CHECK_EQ_U64(test, entry_of(BENCH_COCKTAILS)->want_name[0], 0);
    CHECK_EQ_U64(test, items_bench_menu()->categories.n_changes, 0);
}

static void t_category_change_set_of_an_add_makes_a_local_slot(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELDS_ALL));
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, 3);
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), FIRST_LOCAL), "Специални"));
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->key, 1);
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->flags, POS_CATEGORY_FLAG_LOCAL);
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->want_order, 4);
    CHECK_EQ_STR(test, entry_of(FIRST_LOCAL)->want_name, "Специални");
    CHECK_EQ_U64(test, items_bench_menu()->categories.next_key, 2);
    CHECK_EQ_U64(test, items_bench_menu()->categories.next_change, 2);
}

static void t_update_change_set_writes_in_place_and_clears_the_reason(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(3, BENCH_HOT, POS_CHANGE_UPDATE, POS_CATEGORY_FIELD_ORDER));
    CHECK(test, failed(3, "Group is locked"));
    CHECK_EQ_U64(test, entry_of(BENCH_HOT)->state, POS_STATE_FAILED);
    CHECK_EQ_STR(test, entry_of(BENCH_HOT)->reason, "Group is locked");
    CHECK(test, change_of(3, BENCH_HOT, POS_CHANGE_UPDATE, POS_CATEGORY_FIELD_ORDER));
    CHECK_EQ_U64(test, entry_of(BENCH_HOT)->state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, entry_of(BENCH_HOT)->reason[0], 0);
}

static void t_category_change_set_without_a_slot_counts_unapplied(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, SNACKS, POS_CHANGE_UPDATE, POS_CATEGORY_FIELD_NAME));
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 1);
    for (uint32_t group = 100; items_bench_menu()->n_groups < POS_GROUPS_CAP; group++) CHECK(test, fold_group(group, "Група"));
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 2);
    CHECK_EQ_U64(test, items_bench_menu()->categories.next_key, 0);
    CHECK_EQ_U64(test, items_bench_menu()->categories.n_changes, 0);
}

static void t_category_applied_done_of_an_add_takes_the_outside_id(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELDS_ALL));
    pos_change_set into = bench_change_fact(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL);
    into.group = FIRST_LOCAL;
    CHECK(test, bench_change_set_fact(&into));
    CHECK(test, applied(1, FIRST_LOCAL, NEW_ID, POS_APPLIED_DONE));
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), NEW_ID), "Специални"));
    CHECK_EQ_U64(test, entry_of(NEW_ID)->key, 1);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->flags, 0);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->change, 0);
    CHECK_EQ_I64(test, entry_of(NEW_ID)->order, 4);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].group, NEW_ID);
    CHECK_EQ_U64(test, items_category_of_key(items_bench_menu(), 1), NEW_ID);
}

static void t_applied_add_without_order_resets_the_pos_values(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    CHECK(test, applied(1, FIRST_LOCAL, NEW_ID, POS_APPLIED_DONE));
    CHECK_EQ_I64(test, entry_of(NEW_ID)->order, 0);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->stand, 0);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->flags & POS_CATEGORY_FLAG_LISTED, 0);
}

static void t_category_applied_done_of_an_update_writes_name_and_order(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, list(BENCH_HOT, 7, 0));
    CHECK(test, change_of(1, BENCH_HOT, POS_CHANGE_UPDATE, POS_CATEGORY_FIELDS_ALL));
    CHECK(test, applied(1, BENCH_HOT, BENCH_HOT, POS_APPLIED_DONE));
    CHECK(test, items_bench_is(items_group_name(items_bench_menu(), BENCH_HOT), "Специални"));
    CHECK_EQ_U64(test, items_bench_menu()->groups[1].flags, 0);
    CHECK_EQ_I64(test, entry_of(BENCH_HOT)->order, 4);
    CHECK_EQ_U64(test, entry_of(BENCH_HOT)->flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(test, entry_of(BENCH_HOT)->change, 0);
}

static void t_applied_still_waiting_turns_an_add_into_a_waiting_update(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    CHECK(test, failed(1, "Timeout"));
    CHECK(test, applied(1, FIRST_LOCAL, NEW_ID, POS_APPLIED_STILL_WAITING));
    CHECK_EQ_U64(test, entry_of(NEW_ID)->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->reason[0], 0);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->change, 1);
    CHECK_EQ_U64(test, entry_of(NEW_ID)->flags, 0);
}

static void t_category_applied_for_another_change_or_ref_changes_nothing(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK(test, applied(1, SECOND_LOCAL, NEW_ID, POS_APPLIED_DONE));
    CHECK(test, applied(2, FIRST_LOCAL, NEW_ID, POS_APPLIED_DONE));
    CHECK(test, applied(1, FIRST_LOCAL, BENCH_HOT, POS_APPLIED_DONE));
    CHECK(test, applied(1, FIRST_LOCAL, NEW_ID, 9));
    CHECK(test, applied(1, FIRST_LOCAL, 0, POS_APPLIED_DONE));
    CHECK(test, applied(1, FIRST_LOCAL, SECOND_LOCAL, POS_APPLIED_DONE));
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

static void t_category_failed_stores_the_reason_of_that_change_only(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    CHECK(test, failed(7, "Other"));
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->state, POS_STATE_WAITING);
    CHECK(test, failed(1, "Name exists"));
    CHECK_EQ_U64(test, entry_of(FIRST_LOCAL)->state, POS_STATE_FAILED);
    CHECK_EQ_STR(test, entry_of(FIRST_LOCAL)->reason, "Name exists");
}

static void t_category_dropped_zeroes_the_slot_and_the_entry(ctest_t *test) {
    CHECK(test, start());
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK(test, change_of(1, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    CHECK(test, group_fact(POS_CATEGORY_DROPPED, FIRST_LOCAL));
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, 2);
    CHECK_EQ_U64(test, items_bench_menu()->categories.n_changes, 0);
    before.categories.next_key = 2;
    before.categories.next_change = 2;
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

static void t_group_dropped_also_zeroes_the_entry(ctest_t *test) {
    static const items_category_entry empty;
    CHECK(test, start());
    CHECK(test, list(BENCH_COCKTAILS, 3, POS_CATEGORY_FLAG_EXTRAS));
    CHECK(test, group_fact(POS_GROUP_DROPPED, BENCH_COCKTAILS));
    CHECK_EQ_MEM(test, &items_bench_menu()->categories.entries[0], sizeof empty, &empty, sizeof empty);
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, 1);
}

static void t_category_facts_with_zero_ids_change_nothing(ctest_t *test) {
    CHECK(test, start());
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK(test, change_of(0, FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME));
    CHECK(test, list(0, 3, 0));
    CHECK(test, group_fact(POS_CATEGORY_GONE, 0));
    CHECK(test, group_fact(POS_CATEGORY_DROPPED, 0));
    CHECK(test, failed(0, "Other"));
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("items_fold_category",
    {"category_set_lists_a_category_with_its_pos_values", t_category_set_lists_a_category_with_its_pos_values},
    {"category_set_clears_gone", t_category_set_clears_gone},
    {"category_set_for_an_unknown_group_counts_unapplied", t_category_set_for_an_unknown_group_counts_unapplied},
    {"category_gone_marks_gone_and_frees_the_change", t_category_gone_marks_gone_and_frees_the_change},
    {"category_change_set_of_an_add_makes_a_local_slot", t_category_change_set_of_an_add_makes_a_local_slot},
    {"update_change_set_writes_in_place_and_clears_the_reason",
     t_update_change_set_writes_in_place_and_clears_the_reason},
    {"category_change_set_without_a_slot_counts_unapplied", t_category_change_set_without_a_slot_counts_unapplied},
    {"category_applied_done_of_an_add_takes_the_outside_id", t_category_applied_done_of_an_add_takes_the_outside_id},
    {"applied_add_without_order_resets_the_pos_values", t_applied_add_without_order_resets_the_pos_values},
    {"category_applied_done_of_an_update_writes_name_and_order",
     t_category_applied_done_of_an_update_writes_name_and_order},
    {"applied_still_waiting_turns_an_add_into_a_waiting_update",
     t_applied_still_waiting_turns_an_add_into_a_waiting_update},
    {"category_applied_for_another_change_or_ref_changes_nothing",
     t_category_applied_for_another_change_or_ref_changes_nothing},
    {"category_failed_stores_the_reason_of_that_change_only", t_category_failed_stores_the_reason_of_that_change_only},
    {"category_dropped_zeroes_the_slot_and_the_entry", t_category_dropped_zeroes_the_slot_and_the_entry},
    {"group_dropped_also_zeroes_the_entry", t_group_dropped_also_zeroes_the_entry},
    {"category_facts_with_zero_ids_change_nothing", t_category_facts_with_zero_ids_change_nothing})
