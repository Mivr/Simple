#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog, g_once, g_empty;

static void reset(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    memset(&g_once, 0, sizeof g_once);
    memset(&g_empty, 0, sizeof g_empty);
}

static pos_item_set_t item_set(uint32_t key, uint32_t pos_id, int32_t price_cents) {
    pos_put_item_t put = posfx_item(pos_id, 0, price_cents, POSFX_COCKTAILS);
    pos_item_set_t set;
    memcpy(&set, &put, sizeof set);
    set.key = key;
    set.pos_id = pos_id;
    return set;
}

static void fold(pos_slice_t *catalog, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = posfx_ev(type, payload, bytes);
    pos_fold(catalog, &fact);
}

static void fold_item(uint32_t key, uint32_t pos_id, int32_t price_cents) {
    pos_item_set_t set = item_set(key, pos_id, price_cents);
    fold(&g_catalog, POS_ITEM_SET, &set, sizeof set);
}

static void fold_name(uint32_t key, uint8_t flags, const char *name) {
    pos_item_named_t named;
    memset(&named, 0, sizeof named);
    named.key = key;
    named.flags = flags;
    posfx_copy(named.name, sizeof named.name, name);
    fold(&g_catalog, POS_ITEM_NAMED, &named, sizeof named);
}

static pos_change_set_t change_set(uint32_t change, uint32_t key, uint8_t kind, uint8_t mask) {
    pos_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.key = key;
    set.kind = kind;
    set.mask = mask;
    set.price_cents = 480;
    set.group = POSFX_SOFT;
    if (kind == POS_CHANGE_ADD) {
        set.tax_group = 3;
        set.unit = 4;
    }
    return set;
}

static void fold_change(uint32_t change, uint32_t key, uint8_t kind, uint8_t mask) {
    pos_change_set_t set = change_set(change, key, kind, mask);
    fold(&g_catalog, POS_CHANGE_SET, &set, sizeof set);
}

static void fold_change_name(uint32_t change, const char *name) {
    pos_change_named_t named;
    memset(&named, 0, sizeof named);
    named.change = change;
    posfx_copy(named.name, sizeof named.name, name);
    fold(&g_catalog, POS_CHANGE_NAMED, &named, sizeof named);
}

static void fold_applied(uint32_t change, uint32_t key, uint32_t pos_id, uint8_t outcome) {
    pos_change_applied_t applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.key = key;
    applied.pos_id = pos_id;
    applied.outcome = outcome;
    fold(&g_catalog, POS_CHANGE_APPLIED, &applied, sizeof applied);
}

static void fold_key(uint16_t type, uint32_t key) {
    pos_key_t fact = {key, 0};
    fold(&g_catalog, type, &fact, sizeof fact);
}

static const pos_item_t *item(uint32_t key) {
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (g_catalog.items[slot].key == key) return &g_catalog.items[slot];
    }
    return &g_empty.items[0];
}

static void t_item_set_creates_a_pulled_item_and_moves_next_key(ctest_t *t) {
    reset();
    fold_item(3, POSFX_GIN, 650);
    CHECK_EQ_U64(t, g_catalog.n_items, 1);
    CHECK_EQ_U64(t, item(3)->pos_id, POSFX_GIN);
    CHECK_EQ_I64(t, item(3)->price_cents, 650);
    CHECK_EQ_U64(t, item(3)->tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, item(3)->groups[0], POSFX_COCKTAILS);
    CHECK_EQ_U64(t, item(3)->n_groups, 1);
    CHECK_EQ_U64(t, item(3)->flags, POS_FLAG_PULLED);
    CHECK_EQ_STR(t, item(3)->inv, "BAR-17");
    CHECK_EQ_U64(t, item(3)->last, POS_LAST_NONE);
    CHECK_EQ_U64(t, g_catalog.next_key, 4);
}

static void t_item_set_keeps_the_name_and_clears_gone_and_local(ctest_t *t) {
    reset();
    fold_change(1, 2, POS_CHANGE_ADD, POS_FIELDS_ALL);
    fold_name(2, POS_FLAG_NAME_CUT, "Розова лимонада с мента");
    fold_key(POS_ITEM_GONE, 2);
    fold_item(2, POSFX_LEMONADE, 400);
    CHECK_EQ_U64(t, item(2)->flags, POS_FLAG_PULLED | POS_FLAG_NAME_CUT);
    CHECK_EQ_STR(t, item(2)->name, "Розова лимонада с мента");
}

static void t_item_set_takes_cut_flags_and_records_an_outside_edit(ctest_t *t) {
    pos_item_set_t set = item_set(1, POSFX_GIN, 700);
    reset();
    set.flags = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT | POS_FLAG_OUTSIDE;
    fold(&g_catalog, POS_ITEM_SET, &set, sizeof set);
    CHECK_EQ_U64(t, item(1)->flags, POS_FLAG_PULLED | POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT);
    CHECK_EQ_U64(t, item(1)->last, POS_LAST_OUTSIDE);
}

static void t_item_set_deleted_frees_the_items_change(ctest_t *t) {
    pos_item_set_t set = item_set(1, POSFX_GIN, 650);
    reset();
    fold_item(1, POSFX_GIN, 650);
    fold_change(1, 1, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    CHECK_EQ_U64(t, g_catalog.n_changes, 1);
    set.status = POS_STATUS_DELETED;
    fold(&g_catalog, POS_ITEM_SET, &set, sizeof set);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.changes[0].change, 0);
    CHECK_EQ_U64(t, item(1)->status, POS_STATUS_DELETED);
}

static void t_item_set_without_a_free_slot_counts_unapplied(ctest_t *t) {
    uint32_t key;
    reset();
    for (key = 1; key <= POS_ITEMS_CAP; key++) fold_item(key, key, 100);
    CHECK_EQ_U64(t, g_catalog.n_items, POS_ITEMS_CAP);
    fold_item(POS_ITEMS_CAP + 1, 9999, 100);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
    CHECK_EQ_U64(t, g_catalog.n_items, POS_ITEMS_CAP);
    CHECK_EQ_U64(t, g_catalog.next_key, POS_ITEMS_CAP + 1);
}

static void t_item_named_stores_name_and_cut_flag_and_outside(ctest_t *t) {
    reset();
    fold_item(1, POSFX_GIN, 650);
    fold_name(1, POS_FLAG_NAME_CUT | POS_FLAG_OUTSIDE, "Джин с тоник и краставица");
    CHECK_EQ_STR(t, item(1)->name, "Джин с тоник и краставица");
    CHECK_EQ_U64(t, item(1)->flags, POS_FLAG_PULLED | POS_FLAG_NAME_CUT);
    CHECK_EQ_U64(t, item(1)->last, POS_LAST_OUTSIDE);
    fold_name(1, 0, "Gin tonic");
    CHECK_EQ_U64(t, item(1)->flags, POS_FLAG_PULLED);
}

static void t_item_named_for_an_unknown_key_counts_unapplied(ctest_t *t) {
    reset();
    fold_name(5, 0, "Espresso");
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
    CHECK_EQ_U64(t, g_catalog.n_items, 0);
}

static void t_item_gone_marks_gone_and_frees_the_change(ctest_t *t) {
    reset();
    fold_item(1, POSFX_GIN, 650);
    fold_change(4, 1, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    fold_key(POS_ITEM_GONE, 1);
    CHECK_EQ_U64(t, item(1)->flags, POS_FLAG_PULLED | POS_FLAG_GONE);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.n_items, 1);
}

static void t_item_dropped_frees_the_item_and_its_change(ctest_t *t) {
    reset();
    fold_change(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL);
    fold_key(POS_ITEM_DROPPED, 1);
    CHECK_EQ_U64(t, g_catalog.n_items, 0);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
    CHECK_EQ_U64(t, g_catalog.next_key, 2);
    CHECK_EQ_U64(t, g_catalog.next_change, 2);
    CHECK_EQ_U64(t, g_catalog.items[0].key, 0);
}

static void t_group_set_and_group_dropped_write_and_free_a_group(ctest_t *t) {
    pos_group_t group;
    pos_group_id_t dropped = {POSFX_HOT, 0};
    reset();
    memset(&group, 0, sizeof group);
    group.group = POSFX_HOT;
    posfx_copy(group.name, sizeof group.name, "Топли напитки");
    fold(&g_catalog, POS_GROUP_SET, &group, sizeof group);
    CHECK_EQ_U64(t, g_catalog.n_groups, 1);
    CHECK_EQ_MEM(t, &g_catalog.groups[0], sizeof group, &group, sizeof group);
    fold(&g_catalog, POS_GROUP_DROPPED, &dropped, sizeof dropped);
    CHECK_EQ_U64(t, g_catalog.n_groups, 0);
    CHECK_EQ_U64(t, g_catalog.groups[0].group, 0);
}

static void t_group_set_without_a_free_slot_counts_unapplied(ctest_t *t) {
    pos_group_t group;
    uint32_t id;
    reset();
    memset(&group, 0, sizeof group);
    for (id = 1; id <= POS_GROUPS_CAP + 1u; id++) {
        group.group = id;
        fold(&g_catalog, POS_GROUP_SET, &group, sizeof group);
    }
    CHECK_EQ_U64(t, g_catalog.n_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
}

static void t_change_set_of_an_add_creates_a_local_item(ctest_t *t) {
    reset();
    fold_change(6, 9, POS_CHANGE_ADD, POS_FIELDS_ALL);
    CHECK_EQ_U64(t, g_catalog.n_changes, 1);
    CHECK_EQ_U64(t, g_catalog.n_items, 1);
    CHECK_EQ_U64(t, item(9)->flags, POS_FLAG_LOCAL);
    CHECK_EQ_U64(t, item(9)->pos_id, 0);
    CHECK_EQ_STR(t, item(9)->inv, "CLUB-9");
    CHECK_EQ_I64(t, item(9)->price_cents, 0);
    CHECK_EQ_U64(t, g_catalog.changes[0].state, POS_STATE_WAITING);
    CHECK_EQ_U64(t, g_catalog.changes[0].tax_group, 3);
    CHECK_EQ_U64(t, g_catalog.next_change, 7);
    CHECK_EQ_U64(t, g_catalog.next_key, 10);
}

static void t_change_set_again_keeps_the_name_and_clears_the_reason(ctest_t *t) {
    pos_failure_t failed;
    pos_change_set_t set = change_set(1, 1, POS_CHANGE_UPDATE, POS_FIELD_PRICE | POS_FIELD_NAME);
    reset();
    fold_item(1, POSFX_GIN, 650);
    fold(&g_catalog, POS_CHANGE_SET, &set, sizeof set);
    fold_change_name(1, "Джин тоник");
    memset(&failed, 0, sizeof failed);
    failed.change = 1;
    failed.rev = 1;
    posfx_copy(failed.reason, sizeof failed.reason, "Item is locked");
    fold(&g_catalog, POS_CHANGE_FAILED, &failed, sizeof failed);
    CHECK_EQ_U64(t, g_catalog.changes[0].state, POS_STATE_FAILED);
    CHECK_EQ_STR(t, g_catalog.changes[0].reason, "Item is locked");
    set.rev = 2;
    fold(&g_catalog, POS_CHANGE_SET, &set, sizeof set);
    CHECK_EQ_U64(t, g_catalog.changes[0].state, POS_STATE_WAITING);
    CHECK_EQ_U64(t, g_catalog.changes[0].rev, 2);
    CHECK_EQ_U64(t, g_catalog.changes[0].reason[0], 0);
    CHECK_EQ_STR(t, g_catalog.changes[0].name, "Джин тоник");
    CHECK_EQ_U64(t, g_catalog.n_changes, 1);
}

static void t_change_set_without_room_counts_unapplied(ctest_t *t) {
    uint32_t change;
    reset();
    for (change = 1; change <= POS_CHANGES_CAP; change++) {
        fold_change(change, change, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    }
    fold_change(POS_CHANGES_CAP + 1, 900, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    CHECK_EQ_U64(t, g_catalog.n_changes, POS_CHANGES_CAP);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
}

static void t_change_set_of_an_add_without_an_item_slot_counts_unapplied(ctest_t *t) {
    uint32_t key;
    reset();
    for (key = 1; key <= POS_ITEMS_CAP; key++) fold_item(key, key, 100);
    fold_change(1, 600, POS_CHANGE_ADD, POS_FIELDS_ALL);
    CHECK_EQ_U64(t, g_catalog.n_unapplied, 1);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
}

static void t_change_applied_done_copies_masked_fields_and_frees_the_change(ctest_t *t) {
    reset();
    fold_item(1, POSFX_GIN, 650);
    fold_name(1, POS_FLAG_NAME_CUT, "Gin tonic with a very long name");
    g_catalog.items[0].flags = (uint8_t)(g_catalog.items[0].flags | POS_FLAG_GROUPS_CUT);
    fold_change(2, 1, POS_CHANGE_UPDATE, POS_FIELD_NAME | POS_FIELD_GROUP);
    fold_change_name(2, "Джин");
    fold_applied(2, 1, POSFX_GIN, POS_APPLIED_DONE);
    CHECK_EQ_STR(t, item(1)->name, "Джин");
    CHECK_EQ_U64(t, item(1)->groups[0], POSFX_SOFT);
    CHECK_EQ_U64(t, item(1)->n_groups, 1);
    CHECK_EQ_I64(t, item(1)->price_cents, 650);
    CHECK_EQ_U64(t, item(1)->flags, POS_FLAG_PULLED);
    CHECK_EQ_U64(t, item(1)->last, POS_LAST_APPLIED);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
}

static void t_change_applied_done_of_an_add_ends_local(ctest_t *t) {
    reset();
    fold_change(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL);
    fold_change_name(1, "Айрян");
    fold_applied(1, 1, 240, POS_APPLIED_DONE);
    CHECK_EQ_U64(t, item(1)->pos_id, 240);
    CHECK_EQ_U64(t, item(1)->flags, 0);
    CHECK_EQ_U64(t, item(1)->tax_group, 3);
    CHECK_EQ_U64(t, item(1)->unit, 4);
    CHECK_EQ_I64(t, item(1)->price_cents, 480);
    CHECK_EQ_STR(t, item(1)->name, "Айрян");
    CHECK_EQ_STR(t, item(1)->inv, "CLUB-1");
}

static void t_change_applied_still_waiting_turns_the_change_into_an_update(ctest_t *t) {
    reset();
    fold_change(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL);
    fold_applied(1, 1, 240, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(t, item(1)->pos_id, 240);
    CHECK_EQ_U64(t, item(1)->flags, POS_FLAG_LOCAL);
    CHECK_EQ_U64(t, g_catalog.changes[0].kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, g_catalog.changes[0].state, POS_STATE_WAITING);
    CHECK_EQ_U64(t, g_catalog.n_changes, 1);
}

static void t_rejected_counts_and_saturates(ctest_t *t) {
    pos_rejected_t rejected;
    reset();
    memset(&rejected, 0, sizeof rejected);
    rejected.command = POS_PUT_ITEM;
    rejected.reason = POS_REJECT_BAD_COMMAND;
    fold(&g_catalog, POS_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(t, g_catalog.n_rejected, 1);
    g_catalog.n_rejected = UINT32_MAX;
    fold(&g_catalog, POS_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(t, g_catalog.n_rejected, UINT32_MAX);
}

static void t_commands_wrong_versions_and_null_change_nothing(ctest_t *t) {
    pos_item_set_t set = item_set(1, POSFX_GIN, 650);
    ev_t command = posfx_ev(POS_PUT_ITEM, &set, sizeof set);
    ev_t fact = posfx_ev(POS_ITEM_SET, &set, sizeof set);
    reset();
    pos_fold(&g_catalog, &command);
    fact.h.ver = 2;
    pos_fold(&g_catalog, &fact);
    pos_fold(NULL, &fact);
    pos_fold(&g_catalog, NULL);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_empty, sizeof g_empty);
}

static void fold_maybe_twice(pos_slice_t *catalog, uint16_t type, const void *payload, bool twice) {
    fold(catalog, type, payload, pos_type(type)->payload);
    if (twice) fold(catalog, type, payload, pos_type(type)->payload);
}

static void fold_item_facts(pos_slice_t *catalog, bool twice) {
    pos_item_set_t set = item_set(1, POSFX_GIN, 650);
    pos_item_named_t named = {1, 0, {0}, "Gin tonic"};
    pos_group_t group = {POSFX_COCKTAILS, 0, {0}, "Коктейли"};
    fold_maybe_twice(catalog, POS_ITEM_SET, &set, twice);
    fold_maybe_twice(catalog, POS_ITEM_NAMED, &named, twice);
    fold_maybe_twice(catalog, POS_GROUP_SET, &group, twice);
}

static void fold_change_facts(pos_slice_t *catalog, bool twice) {
    pos_change_set_t change = change_set(1, 2, POS_CHANGE_ADD, POS_FIELDS_ALL);
    pos_change_named_t change_name = {1, 0, "Айрян"};
    pos_failure_t failed = {1, 1, "Item is locked"};
    pos_key_t gone = {1, 0};
    fold_maybe_twice(catalog, POS_CHANGE_SET, &change, twice);
    fold_maybe_twice(catalog, POS_CHANGE_NAMED, &change_name, twice);
    fold_maybe_twice(catalog, POS_CHANGE_FAILED, &failed, twice);
    fold_maybe_twice(catalog, POS_ITEM_GONE, &gone, twice);
}

static void fold_every_state_fact(pos_slice_t *catalog, bool twice) {
    fold_item_facts(catalog, twice);
    fold_change_facts(catalog, twice);
}

static void t_every_state_fact_applied_twice_gives_the_bytes_of_once(ctest_t *t) {
    pos_change_applied_t applied = {1, 1, 2, 240, POS_APPLIED_DONE, {0}};
    pos_key_t dropped = {1, 0};
    pos_group_id_t group = {POSFX_COCKTAILS, 0};
    reset();
    fold_every_state_fact(&g_once, false);
    fold_every_state_fact(&g_catalog, true);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_once, sizeof g_once);
    fold(&g_once, POS_CHANGE_APPLIED, &applied, sizeof applied);
    fold(&g_once, POS_ITEM_DROPPED, &dropped, sizeof dropped);
    fold(&g_once, POS_GROUP_DROPPED, &group, sizeof group);
    fold(&g_catalog, POS_CHANGE_APPLIED, &applied, sizeof applied);
    fold(&g_catalog, POS_CHANGE_APPLIED, &applied, sizeof applied);
    fold(&g_catalog, POS_ITEM_DROPPED, &dropped, sizeof dropped);
    fold(&g_catalog, POS_ITEM_DROPPED, &dropped, sizeof dropped);
    fold(&g_catalog, POS_GROUP_DROPPED, &group, sizeof group);
    fold(&g_catalog, POS_GROUP_DROPPED, &group, sizeof group);
    CHECK_EQ_MEM(t, &g_catalog, sizeof g_catalog, &g_once, sizeof g_once);
    CHECK_EQ_U64(t, g_once.n_items, 1);
}

CTEST_SUITE("catalog_fold",
    {"item_set_creates_a_pulled_item_and_moves_next_key", t_item_set_creates_a_pulled_item_and_moves_next_key},
    {"item_set_keeps_the_name_and_clears_gone_and_local", t_item_set_keeps_the_name_and_clears_gone_and_local},
    {"item_set_takes_cut_flags_and_records_an_outside_edit", t_item_set_takes_cut_flags_and_records_an_outside_edit},
    {"item_set_deleted_frees_the_items_change", t_item_set_deleted_frees_the_items_change},
    {"item_set_without_a_free_slot_counts_unapplied", t_item_set_without_a_free_slot_counts_unapplied},
    {"item_named_stores_name_and_cut_flag_and_outside", t_item_named_stores_name_and_cut_flag_and_outside},
    {"item_named_for_an_unknown_key_counts_unapplied", t_item_named_for_an_unknown_key_counts_unapplied},
    {"item_gone_marks_gone_and_frees_the_change", t_item_gone_marks_gone_and_frees_the_change},
    {"item_dropped_frees_the_item_and_its_change", t_item_dropped_frees_the_item_and_its_change},
    {"group_set_and_group_dropped_write_and_free_a_group", t_group_set_and_group_dropped_write_and_free_a_group},
    {"group_set_without_a_free_slot_counts_unapplied", t_group_set_without_a_free_slot_counts_unapplied},
    {"change_set_of_an_add_creates_a_local_item", t_change_set_of_an_add_creates_a_local_item},
    {"change_set_again_keeps_the_name_and_clears_the_reason", t_change_set_again_keeps_the_name_and_clears_the_reason},
    {"change_set_without_room_counts_unapplied", t_change_set_without_room_counts_unapplied},
    {"change_set_of_an_add_without_an_item_slot_counts_unapplied",
     t_change_set_of_an_add_without_an_item_slot_counts_unapplied},
    {"change_applied_done_copies_masked_fields_and_frees_the_change",
     t_change_applied_done_copies_masked_fields_and_frees_the_change},
    {"change_applied_done_of_an_add_ends_local", t_change_applied_done_of_an_add_ends_local},
    {"change_applied_still_waiting_turns_the_change_into_an_update",
     t_change_applied_still_waiting_turns_the_change_into_an_update},
    {"rejected_counts_and_saturates", t_rejected_counts_and_saturates},
    {"commands_wrong_versions_and_null_change_nothing", t_commands_wrong_versions_and_null_change_nothing},
    {"every_state_fact_applied_twice_gives_the_bytes_of_once",
     t_every_state_fact_applied_twice_gives_the_bytes_of_once})
