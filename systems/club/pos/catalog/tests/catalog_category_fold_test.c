#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/catfx.h"

static pos_slice_t g_catalog, g_once, g_before;

static void fold(pos_slice_t *catalog, uint16_t type, const void *payload) {
    ev_t fact = posfx_ev(type, payload, pos_type(type)->payload);
    pos_fold(catalog, &fact);
}

static void fold_group(pos_slice_t *catalog, uint32_t group, uint8_t flags, const char *name) {
    pos_group_t set;
    memset(&set, 0, sizeof set);
    set.group = group;
    set.flags = flags;
    posfx_copy(set.name, sizeof set.name, name);
    fold(catalog, POS_GROUP_SET, &set);
}

static pos_category_set_t listing(uint32_t group, int32_t order, uint8_t flags) {
    pos_category_set_t set;
    memset(&set, 0, sizeof set);
    set.group = group;
    set.order = order;
    set.flags = flags;
    if ((flags & POS_CATEGORY_FLAG_EXTRAS) != 0) {
        set.stand = CATFX_STAND;
        posfx_copy(set.stand_name, sizeof set.stand_name, "Бар 1");
    }
    return set;
}

static pos_category_change_set_t change_of(uint32_t change, uint32_t group, uint8_t kind, uint8_t mask) {
    pos_category_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.group = group;
    set.kind = kind;
    set.mask = mask;
    if ((mask & POS_CATEGORY_FIELD_ORDER) != 0) set.order = 4;
    if ((mask & POS_CATEGORY_FIELD_NAME) != 0) posfx_copy(set.name, sizeof set.name, "Специални");
    return set;
}

static pos_category_applied_t applied_of(uint32_t change, uint32_t group, uint32_t pos_group, uint8_t outcome) {
    pos_category_applied_t applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.group = group;
    applied.pos_group = pos_group;
    applied.outcome = outcome;
    return applied;
}

static void start(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    memset(&g_once, 0, sizeof g_once);
    fold_group(&g_catalog, POSFX_COCKTAILS, 0, "Коктейли");
    fold_group(&g_catalog, POSFX_HOT, POS_FLAG_NAME_CUT, "Hot drinks");
}

static void fold_local_add(uint8_t mask) {
    pos_category_change_set_t set = change_of(1, CATFX_FIRST_LOCAL, POS_CHANGE_ADD, mask);
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &set);
}

static void fold_item_change_into(uint32_t group) {
    pos_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = 1;
    set.rev = 1;
    set.key = 9;
    set.group = group;
    set.tax_group = POSFX_TAX;
    set.unit = POSFX_UNIT;
    set.kind = POS_CHANGE_ADD;
    set.mask = POS_FIELDS_ALL;
    fold(&g_catalog, POS_CHANGE_SET, &set);
}

static void t_category_set_lists_a_category_with_its_pos_values(ctest_t *t) {
    pos_category_set_t set = listing(POSFX_COCKTAILS, -3, POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT);
    const pos_category_t *entry;
    start();
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    entry = catfx_entry(&g_catalog, POSFX_COCKTAILS);
    CHECK_EQ_U64(t, entry->flags,
                 POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT);
    CHECK_EQ_I64(t, entry->order, -3);
    CHECK_EQ_U64(t, entry->stand, CATFX_STAND);
    CHECK_EQ_STR(t, entry->stand_name, "Бар 1");
    set = listing(POSFX_COCKTAILS, 5, 0);
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    CHECK_EQ_U64(t, entry->flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(t, entry->stand, 0);
    CHECK_EQ_U64(t, entry->stand_name[0], 0);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 0);
}

static void t_category_set_clears_gone(ctest_t *t) {
    pos_category_set_t set = listing(POSFX_COCKTAILS, 3, 0);
    pos_group_id_t gone = {POSFX_COCKTAILS, 0};
    start();
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    fold(&g_catalog, POS_CATEGORY_GONE, &gone);
    CHECK_EQ_U64(t, catfx_entry(&g_catalog, POSFX_COCKTAILS)->flags, POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    CHECK_EQ_U64(t, catfx_entry(&g_catalog, POSFX_COCKTAILS)->flags, POS_CATEGORY_FLAG_LISTED);
}

static void t_category_set_for_an_unknown_group_counts_unapplied(ctest_t *t) {
    pos_category_set_t set = listing(CATFX_SNACKS, 3, 0);
    start();
    g_once = g_catalog;
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
    g_catalog.n_unapplied = 0;
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_once, sizeof g_once);
}

static void t_category_gone_marks_gone_and_frees_the_change(ctest_t *t) {
    pos_category_set_t set = listing(POSFX_COCKTAILS, 3, 0);
    pos_category_change_set_t change = change_of(1, POSFX_COCKTAILS, POS_CHANGE_UPDATE, POS_CATEGORY_FIELDS_ALL);
    pos_group_id_t gone = {POSFX_COCKTAILS, 0};
    const pos_category_t *entry;
    start();
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &change);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 1);
    fold(&g_catalog, POS_CATEGORY_GONE, &gone);
    entry = catfx_entry(&g_catalog, POSFX_COCKTAILS);
    CHECK_EQ_U64(t, entry->change, 0);
    CHECK_EQ_U64(t, entry->rev, 0);
    CHECK_EQ_U64(t, entry->mask, 0);
    CHECK_EQ_U64(t, entry->want_name[0], 0);
    CHECK_EQ_I64(t, entry->order, 3);
    CHECK_EQ_U64(t, entry->flags, POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.categories.next_change, 2);
}

static void t_category_change_set_of_an_add_makes_a_local_slot(ctest_t *t) {
    const pos_category_t *entry;
    start();
    fold_local_add(POS_CATEGORY_FIELDS_ALL);
    entry = catfx_entry(&g_catalog, CATFX_FIRST_LOCAL);
    CHECK_EQ_U64(t, g_catalog.n_groups, 3);
    CHECK_EQ_U64(t, pos_group_name(&g_catalog, CATFX_FIRST_LOCAL).len, strlen("Специални"));
    CHECK_EQ_U64(t, entry->key, 1);
    CHECK_EQ_U64(t, entry->flags, POS_CATEGORY_FLAG_LOCAL);
    CHECK_EQ_U64(t, entry->state, POS_STATE_WAITING);
    CHECK_EQ_U64(t, entry->kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, entry->want_order, 4);
    CHECK_EQ_STR(t, entry->want_name, "Специални");
    CHECK_EQ_U64(t, g_catalog.categories.next_key, 2);
    CHECK_EQ_U64(t, g_catalog.categories.next_change, 2);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 1);
    CHECK_EQ_U64(t, g_catalog.next_change, 0);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
}

static void t_update_change_set_writes_in_place_and_clears_the_reason(ctest_t *t) {
    pos_category_change_set_t change = change_of(3, POSFX_HOT, POS_CHANGE_UPDATE, POS_CATEGORY_FIELD_ORDER);
    pos_failure_t failed = {3, 1, "Group is locked"};
    const pos_category_t *entry;
    start();
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &change);
    fold(&g_catalog, POS_CATEGORY_FAILED, &failed);
    entry = catfx_entry(&g_catalog, POSFX_HOT);
    CHECK_EQ_U64(t, entry->state, POS_STATE_FAILED);
    CHECK_EQ_STR(t, entry->reason, "Group is locked");
    change.rev = 2;
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &change);
    CHECK_EQ_U64(t, entry->state, POS_STATE_WAITING);
    CHECK_EQ_U64(t, entry->rev, 2);
    CHECK_EQ_U64(t, entry->reason[0], 0);
    CHECK_EQ_U64(t, entry->key, 0);
    CHECK_EQ_U64(t, g_catalog.n_groups, 2);
    CHECK_EQ_U64(t, g_catalog.categories.next_key, 0);
    CHECK_EQ_U64(t, g_catalog.categories.next_change, 4);
}

static void t_category_change_set_without_a_slot_counts_unapplied(ctest_t *t) {
    pos_category_change_set_t update = change_of(1, CATFX_SNACKS, POS_CHANGE_UPDATE, POS_CATEGORY_FIELD_NAME);
    uint32_t group;
    start();
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &update);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
    for (group = 100; g_catalog.n_groups < POS_GROUPS_CAP; group++) fold_group(&g_catalog, group, 0, "Група");
    fold_local_add(POS_CATEGORY_FIELD_NAME);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 2);
    CHECK_EQ_U64(t, g_catalog.categories.next_key, 0);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
}

static void t_category_applied_done_of_an_add_takes_the_outside_id(ctest_t *t) {
    pos_category_applied_t applied = applied_of(1, CATFX_FIRST_LOCAL, CATFX_NEW_ID, POS_APPLIED_DONE);
    const pos_category_t *entry;
    start();
    fold_local_add(POS_CATEGORY_FIELDS_ALL);
    fold_item_change_into(CATFX_FIRST_LOCAL);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &applied);
    entry = catfx_entry(&g_catalog, CATFX_NEW_ID);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, CATFX_NEW_ID), "Специални"));
    CHECK_EQ_U64(t, entry->key, 1);
    CHECK_EQ_U64(t, entry->flags, 0);
    CHECK_EQ_U64(t, entry->change, 0);
    CHECK_EQ_I64(t, entry->order, 4);
    CHECK_EQ_U64(t, g_catalog.changes[0].group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, pos_category_of_key(&g_catalog, 1), CATFX_NEW_ID);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.n_groups, 3);
}

static void t_applied_add_without_order_resets_the_pos_values(ctest_t *t) {
    pos_category_applied_t applied = applied_of(1, CATFX_FIRST_LOCAL, CATFX_NEW_ID, POS_APPLIED_DONE);
    const pos_category_t *entry;
    start();
    fold_local_add(POS_CATEGORY_FIELD_NAME);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &applied);
    entry = catfx_entry(&g_catalog, CATFX_NEW_ID);
    CHECK_EQ_I64(t, entry->order, 0);
    CHECK_EQ_U64(t, entry->stand, 0);
    CHECK_EQ_U64(t, entry->flags & POS_CATEGORY_FLAG_LISTED, 0);
}

static void t_category_applied_done_of_an_update_writes_name_and_order(ctest_t *t) {
    pos_category_set_t set = listing(POSFX_HOT, 7, 0);
    pos_category_change_set_t change = change_of(1, POSFX_HOT, POS_CHANGE_UPDATE, POS_CATEGORY_FIELDS_ALL);
    pos_category_applied_t applied = applied_of(1, POSFX_HOT, POSFX_HOT, POS_APPLIED_DONE);
    const pos_category_t *entry;
    start();
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &change);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &applied);
    entry = catfx_entry(&g_catalog, POSFX_HOT);
    CHECK(t, posfx_is(pos_group_name(&g_catalog, POSFX_HOT), "Специални"));
    CHECK_EQ_U64(t, g_catalog.groups[1].flags, 0);
    CHECK_EQ_I64(t, entry->order, 4);
    CHECK_EQ_U64(t, entry->flags, POS_CATEGORY_FLAG_LISTED);
    CHECK_EQ_U64(t, entry->change, 0);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
}

static void t_applied_still_waiting_turns_an_add_into_a_waiting_update(ctest_t *t) {
    pos_category_applied_t applied = applied_of(1, CATFX_FIRST_LOCAL, CATFX_NEW_ID, POS_APPLIED_STILL_WAITING);
    pos_failure_t failed = {1, 1, "Timeout"};
    const pos_category_t *entry;
    start();
    fold_local_add(POS_CATEGORY_FIELD_NAME);
    fold_item_change_into(CATFX_FIRST_LOCAL);
    fold(&g_catalog, POS_CATEGORY_FAILED, &failed);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &applied);
    entry = catfx_entry(&g_catalog, CATFX_NEW_ID);
    CHECK_EQ_U64(t, entry->kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, entry->state, POS_STATE_WAITING);
    CHECK_EQ_U64(t, entry->reason[0], 0);
    CHECK_EQ_U64(t, entry->change, 1);
    CHECK_EQ_U64(t, entry->flags, 0);
    CHECK_EQ_U64(t, g_catalog.changes[0].group, CATFX_NEW_ID);
    CHECK_EQ_U64(t, pos_group_name(&g_catalog, CATFX_NEW_ID).len, strlen("Специални"));
}

static void t_category_applied_for_another_change_or_ref_changes_nothing(ctest_t *t) {
    pos_category_applied_t wrong_ref = applied_of(1, CATFX_SECOND_LOCAL, CATFX_NEW_ID, POS_APPLIED_DONE);
    pos_category_applied_t wrong_change = applied_of(2, CATFX_FIRST_LOCAL, CATFX_NEW_ID, POS_APPLIED_DONE);
    pos_category_applied_t taken = applied_of(1, CATFX_FIRST_LOCAL, POSFX_HOT, POS_APPLIED_DONE);
    pos_category_applied_t odd = applied_of(1, CATFX_FIRST_LOCAL, CATFX_NEW_ID, 9);
    start();
    fold_local_add(POS_CATEGORY_FIELD_NAME);
    g_once = g_catalog;
    fold(&g_catalog, POS_CATEGORY_APPLIED, &wrong_ref);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &wrong_change);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &taken);
    fold(&g_catalog, POS_CATEGORY_APPLIED, &odd);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_once, sizeof g_once);
}

static void t_category_failed_stores_the_reason_of_that_change_only(ctest_t *t) {
    pos_failure_t failed = {1, 1, "Name exists"};
    pos_failure_t unknown = {7, 1, "Other"};
    start();
    fold_local_add(POS_CATEGORY_FIELD_NAME);
    fold(&g_catalog, POS_CATEGORY_FAILED, &unknown);
    CHECK_EQ_U64(t, catfx_entry(&g_catalog, CATFX_FIRST_LOCAL)->state, POS_STATE_WAITING);
    fold(&g_catalog, POS_CATEGORY_FAILED, &failed);
    CHECK_EQ_U64(t, catfx_entry(&g_catalog, CATFX_FIRST_LOCAL)->state, POS_STATE_FAILED);
    CHECK_EQ_STR(t, catfx_entry(&g_catalog, CATFX_FIRST_LOCAL)->reason, "Name exists");
}

static void t_category_dropped_zeroes_the_slot_and_the_entry(ctest_t *t) {
    pos_group_id_t dropped = {CATFX_FIRST_LOCAL, 0};
    start();
    g_before = g_catalog;
    fold_local_add(POS_CATEGORY_FIELD_NAME);
    fold(&g_catalog, POS_CATEGORY_DROPPED, &dropped);
    CHECK_EQ_U64(t, g_catalog.n_groups, 2);
    CHECK_EQ_U64(t, g_catalog.categories.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.categories.next_key, 2);
    g_catalog.categories.next_key = 0;
    g_catalog.categories.next_change = 0;
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_before, sizeof g_before);
}

static void t_group_dropped_also_zeroes_the_entry(ctest_t *t) {
    pos_category_set_t set = listing(POSFX_COCKTAILS, 3, POS_CATEGORY_FLAG_EXTRAS);
    pos_group_id_t dropped = {POSFX_COCKTAILS, 0};
    start();
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    fold(&g_catalog, POS_GROUP_DROPPED, &dropped);
    CHECK_EQ_MEM(t, &g_catalog.categories.entries[0], sizeof(pos_category_t), &g_once.categories.entries[0],
                 sizeof(pos_category_t));
    CHECK_EQ_U64(t, g_catalog.n_groups, 1);
}

static void fold_twice(pos_slice_t *catalog, uint16_t type, const void *payload, bool twice) {
    fold(catalog, type, payload);
    if (twice) fold(catalog, type, payload);
}

static void fold_every_category_fact(pos_slice_t *catalog, bool twice) {
    pos_category_set_t set = listing(POSFX_HOT, 7, POS_CATEGORY_FLAG_STAND_CUT);
    pos_category_change_set_t add = change_of(1, CATFX_FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELDS_ALL);
    pos_category_change_set_t update = change_of(2, POSFX_HOT, POS_CHANGE_UPDATE, POS_CATEGORY_FIELD_NAME);
    pos_category_applied_t waiting = applied_of(1, CATFX_FIRST_LOCAL, CATFX_NEW_ID, POS_APPLIED_STILL_WAITING);
    pos_category_applied_t done = applied_of(2, POSFX_HOT, POSFX_HOT, POS_APPLIED_DONE);
    pos_failure_t failed = {1, 1, "Timeout"};
    pos_group_id_t gone = {POSFX_COCKTAILS, 0}, dropped = {CATFX_NEW_ID, 0};
    fold_twice(catalog, POS_CATEGORY_SET, &set, twice);
    fold_twice(catalog, POS_CATEGORY_CHANGE_SET, &add, twice);
    fold_twice(catalog, POS_CATEGORY_CHANGE_SET, &update, twice);
    fold_twice(catalog, POS_CATEGORY_FAILED, &failed, twice);
    fold_twice(catalog, POS_CATEGORY_APPLIED, &waiting, twice);
    fold_twice(catalog, POS_CATEGORY_APPLIED, &done, twice);
    fold_twice(catalog, POS_CATEGORY_GONE, &gone, twice);
    fold_twice(catalog, POS_CATEGORY_DROPPED, &dropped, twice);
}

static void t_every_category_fact_applied_twice_gives_the_bytes_of_once(ctest_t *t) {
    start();
    g_once = g_catalog;
    fold_every_category_fact(&g_once, false);
    fold_every_category_fact(&g_catalog, true);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_once, sizeof g_once);
    CHECK_EQ_U64(t, g_once.n_groups, 2);
    CHECK_EQ_U64(t, g_once.categories.next_key, 2);
    CHECK_EQ_U64(t, g_once.categories.next_change, 3);
}

static void fold_command_and_other_version(void) {
    pos_put_category_t put = catfx_listing(POSFX_COCKTAILS, 0, 3);
    ev_t event = posfx_ev(POS_PUT_CATEGORY, &put, sizeof put);
    pos_fold(&g_catalog, &event);
    event = posfx_ev(POS_CATEGORY_GONE, &(pos_group_id_t){POSFX_COCKTAILS, 0}, sizeof(pos_group_id_t));
    event.h.ver = 2;
    pos_fold(&g_catalog, &event);
}

static void t_category_commands_zero_ids_and_wrong_versions_change_nothing(ctest_t *t) {
    pos_category_change_set_t zero = change_of(0, CATFX_FIRST_LOCAL, POS_CHANGE_ADD, POS_CATEGORY_FIELD_NAME);
    pos_category_set_t set = listing(0, 3, 0);
    pos_group_id_t gone = {0, 0};
    start();
    g_once = g_catalog;
    fold_command_and_other_version();
    fold(&g_catalog, POS_CATEGORY_SET, &set);
    fold(&g_catalog, POS_CATEGORY_CHANGE_SET, &zero);
    fold(&g_catalog, POS_CATEGORY_GONE, &gone);
    fold(&g_catalog, POS_CATEGORY_DROPPED, &gone);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_once, sizeof g_once);
}

CTEST_SUITE("catalog_category_fold",
    {"category_set_lists_a_category_with_its_pos_values", t_category_set_lists_a_category_with_its_pos_values},
    {"category_set_clears_gone", t_category_set_clears_gone},
    {"category_set_for_an_unknown_group_counts_unapplied", t_category_set_for_an_unknown_group_counts_unapplied},
    {"category_gone_marks_gone_and_frees_the_change", t_category_gone_marks_gone_and_frees_the_change},
    {"category_change_set_of_an_add_makes_a_local_slot", t_category_change_set_of_an_add_makes_a_local_slot},
    {"update_change_set_writes_in_place_and_clears_the_reason",
     t_update_change_set_writes_in_place_and_clears_the_reason},
    {"category_change_set_without_a_slot_counts_unapplied", t_category_change_set_without_a_slot_counts_unapplied},
    {"category_applied_done_of_an_add_takes_the_outside_id", t_category_applied_done_of_an_add_takes_the_outside_id},
    {"applied_add_without_order_resets_the_pos_values",
     t_applied_add_without_order_resets_the_pos_values},
    {"category_applied_done_of_an_update_writes_name_and_order",
     t_category_applied_done_of_an_update_writes_name_and_order},
    {"applied_still_waiting_turns_an_add_into_a_waiting_update",
     t_applied_still_waiting_turns_an_add_into_a_waiting_update},
    {"category_applied_for_another_change_or_ref_changes_nothing",
     t_category_applied_for_another_change_or_ref_changes_nothing},
    {"category_failed_stores_the_reason_of_that_change_only", t_category_failed_stores_the_reason_of_that_change_only},
    {"category_dropped_zeroes_the_slot_and_the_entry", t_category_dropped_zeroes_the_slot_and_the_entry},
    {"group_dropped_also_zeroes_the_entry", t_group_dropped_also_zeroes_the_entry},
    {"every_category_fact_applied_twice_gives_the_bytes_of_once",
     t_every_category_fact_applied_twice_gives_the_bytes_of_once},
    {"category_commands_zero_ids_and_wrong_versions_change_nothing",
     t_category_commands_zero_ids_and_wrong_versions_change_nothing})
