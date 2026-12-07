#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static items_menu once;

static pos_item_set item_set(uint32_t key, uint32_t pos_id, int32_t price_cents) {
    pos_put_item put = bench_item(pos_id, 0, price_cents, BENCH_COCKTAILS);
    pos_item_set set;
    memcpy(&set, &put, sizeof set);
    set.key = key;
    set.pos_id = pos_id;
    return set;
}

static bool fold_item(uint32_t key, uint32_t pos_id, int32_t price_cents) {
    pos_item_set set = item_set(key, pos_id, price_cents);
    return items_bench_fold(POS_ITEM_SET, &set, sizeof set);
}

static bool fold_name(uint32_t key, uint8_t flags, const char *name) {
    pos_item_named named = {.key = key, .flags = flags};
    bench_copy(named.name, sizeof named.name, name);
    return items_bench_fold(POS_ITEM_NAMED, &named, sizeof named);
}

static bool fold_key(uint16_t kind, uint32_t key) {
    pos_key fact = {.key = key};
    return items_bench_fold(kind, &fact, sizeof fact);
}

static const items_item *item(uint32_t key) {
    static const items_item empty;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (items_bench_menu()->items[slot].key == key) return &items_bench_menu()->items[slot];
    }
    return &empty;
}

static void t_item_set_creates_a_pulled_item_and_moves_next_key(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, fold_item(3, BENCH_GIN, 650));
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 1);
    CHECK_EQ_U64(test, item(3)->pos_id, BENCH_GIN);
    CHECK_EQ_I64(test, item(3)->price_cents, 650);
    CHECK_EQ_U64(test, item(3)->tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, item(3)->groups[0], BENCH_COCKTAILS);
    CHECK_EQ_U64(test, item(3)->n_groups, 1);
    CHECK_EQ_U64(test, item(3)->flags, POS_FLAG_PULLED);
    CHECK_EQ_STR(test, item(3)->inv, "BAR-17");
    CHECK_EQ_U64(test, item(3)->last, ITEMS_LAST_NONE);
    CHECK_EQ_U64(test, items_bench_menu()->next_key, 4);
}

static void t_item_set_keeps_the_name_and_clears_gone_and_local(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, bench_change_set(1, 2, POS_CHANGE_ADD, POS_FIELDS_ALL));
    CHECK(test, fold_name(2, POS_FLAG_NAME_CUT, "Розова лимонада с мента"));
    CHECK(test, fold_key(POS_ITEM_GONE, 2));
    CHECK(test, fold_item(2, BENCH_LEMONADE, 400));
    CHECK_EQ_U64(test, item(2)->flags, POS_FLAG_PULLED | POS_FLAG_NAME_CUT);
    CHECK_EQ_STR(test, item(2)->name, "Розова лимонада с мента");
}

static void t_item_set_takes_cut_flags_and_records_an_outside_edit(ctest_t *test) {
    pos_item_set set = item_set(1, BENCH_GIN, 700);
    CHECK(test, items_bench_open());
    set.flags = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT | POS_FLAG_OUTSIDE;
    CHECK(test, items_bench_fold(POS_ITEM_SET, &set, sizeof set));
    CHECK_EQ_U64(test, item(1)->flags, POS_FLAG_PULLED | POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT);
    CHECK_EQ_U64(test, item(1)->last, ITEMS_LAST_OUTSIDE);
}

static void t_item_set_deleted_frees_the_items_change(ctest_t *test) {
    pos_item_set set = item_set(1, BENCH_GIN, 650);
    CHECK(test, items_bench_open());
    CHECK(test, fold_item(1, BENCH_GIN, 650));
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_UPDATE, POS_FIELD_PRICE));
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 1);
    set.status = POS_STATUS_DELETED;
    CHECK(test, items_bench_fold(POS_ITEM_SET, &set, sizeof set));
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].change, 0);
    CHECK_EQ_U64(test, item(1)->status, POS_STATUS_DELETED);
}

static void t_item_set_without_a_free_slot_counts_unapplied(ctest_t *test) {
    CHECK(test, items_bench_open());
    for (uint32_t key = 1; key <= POS_ITEMS_CAP; key++) items_bench_image()->items[key - 1u].key = key;
    items_bench_image()->n_items = POS_ITEMS_CAP;
    items_bench_image()->next_key = POS_ITEMS_CAP + 1u;
    CHECK(test, items_bench_preset_image());
    CHECK(test, fold_item(POS_ITEMS_CAP + 1u, 9999, 100));
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 1);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, POS_ITEMS_CAP);
    CHECK_EQ_U64(test, items_bench_menu()->next_key, POS_ITEMS_CAP + 1u);
}

static void t_item_named_stores_name_and_cut_flag_and_outside(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, fold_item(1, BENCH_GIN, 650));
    CHECK(test, fold_name(1, POS_FLAG_NAME_CUT | POS_FLAG_OUTSIDE, "Джин с тоник и краставица"));
    CHECK_EQ_STR(test, item(1)->name, "Джин с тоник и краставица");
    CHECK_EQ_U64(test, item(1)->flags, POS_FLAG_PULLED | POS_FLAG_NAME_CUT);
    CHECK_EQ_U64(test, item(1)->last, ITEMS_LAST_OUTSIDE);
    CHECK(test, fold_name(1, 0, "Gin tonic"));
    CHECK_EQ_U64(test, item(1)->flags, POS_FLAG_PULLED);
}

static void t_item_named_for_an_unknown_key_counts_unapplied(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, fold_name(5, 0, "Espresso"));
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 1);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 0);
}

static void t_item_gone_marks_gone_and_frees_the_change(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, fold_item(1, BENCH_GIN, 650));
    CHECK(test, bench_change_set(4, 1, POS_CHANGE_UPDATE, POS_FIELD_PRICE));
    CHECK(test, fold_key(POS_ITEM_GONE, 1));
    CHECK_EQ_U64(test, item(1)->flags, POS_FLAG_PULLED | POS_FLAG_GONE);
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 1);
}

static void t_item_dropped_frees_the_item_and_its_change(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL));
    CHECK(test, fold_key(POS_ITEM_DROPPED, 1));
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 0);
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 0);
    CHECK_EQ_U64(test, items_bench_menu()->next_key, 2);
    CHECK_EQ_U64(test, items_bench_menu()->next_change, 2);
    CHECK_EQ_U64(test, items_bench_menu()->items[0].key, 0);
}

static void t_group_set_and_group_dropped_write_and_free_a_group(ctest_t *test) {
    pos_group group = {.group = BENCH_HOT};
    pos_group_id dropped = {.group = BENCH_HOT};
    CHECK(test, items_bench_open());
    bench_copy(group.name, sizeof group.name, "Топли напитки");
    CHECK(test, items_bench_fold(POS_GROUP_SET, &group, sizeof group));
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, 1);
    CHECK_EQ_MEM(test, &items_bench_menu()->groups[0], sizeof group, &group, sizeof group);
    CHECK(test, items_bench_fold(POS_GROUP_DROPPED, &dropped, sizeof dropped));
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, 0);
    CHECK_EQ_U64(test, items_bench_menu()->groups[0].group, 0);
}

static void t_group_set_without_a_free_slot_counts_unapplied(ctest_t *test) {
    pos_group group = {.group = 0};
    CHECK(test, items_bench_open());
    for (uint32_t number = 1; number <= POS_GROUPS_CAP + 1u; number++) {
        group.group = number;
        CHECK(test, items_bench_fold(POS_GROUP_SET, &group, sizeof group));
    }
    CHECK_EQ_U64(test, items_bench_menu()->n_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 1);
}

static void t_rejected_counts_and_saturates(ctest_t *test) {
    pos_rejected rejected = {.command = POS_COMMAND_PUT_ITEM, .reason = POS_REJECT_BAD_COMMAND};
    CHECK(test, items_bench_open());
    CHECK(test, items_bench_fold(POS_REJECTED, &rejected, sizeof rejected));
    CHECK_EQ_U64(test, items_bench_menu()->n_rejected, 1);
    items_bench_image()->n_rejected = UINT32_MAX;
    CHECK(test, items_bench_preset_image());
    CHECK(test, items_bench_fold(POS_REJECTED, &rejected, sizeof rejected));
    CHECK_EQ_U64(test, items_bench_menu()->n_rejected, UINT32_MAX);
}

static bool fold_each(bool twice) {
    pos_item_set set = item_set(1, BENCH_GIN, 650);
    pos_item_named named = {.key = 1, .name = "Gin tonic"};
    pos_group group = {.group = BENCH_COCKTAILS, .name = "Коктейли"};
    pos_change_set change = bench_change_fact(1, 2, POS_CHANGE_ADD, POS_FIELDS_ALL);
    pos_change_named change_name = {.change = 1, .name = "Айрян"};
    pos_failure failed = {.change = 1, .rev = 1, .reason = "Item is locked"};
    pos_key gone = {.key = 1};
    bool folded = true;
    for (uint32_t round = 0; round < (twice ? 2u : 1u); round++) {
        folded = folded && items_bench_fold(POS_ITEM_SET, &set, sizeof set) && items_bench_fold(POS_ITEM_NAMED, &named, sizeof named);
        folded = folded && items_bench_fold(POS_GROUP_SET, &group, sizeof group);
        folded = folded && bench_change_set_fact(&change) && items_bench_fold(POS_CHANGE_NAMED, &change_name, sizeof change_name);
        folded = folded && items_bench_fold(POS_CHANGE_FAILED, &failed, sizeof failed) && items_bench_fold(POS_ITEM_GONE, &gone, sizeof gone);
    }
    return folded;
}

static bool fold_ends(bool twice) {
    pos_change_applied applied = {.change = 1, .rev = 1, .key = 2, .pos_id = 240, .outcome = POS_APPLIED_DONE};
    pos_key dropped = {.key = 1};
    pos_group_id group = {.group = BENCH_COCKTAILS};
    bool folded = true;
    for (uint32_t round = 0; round < (twice ? 2u : 1u); round++) {
        folded = folded && items_bench_fold(POS_CHANGE_APPLIED, &applied, sizeof applied);
        folded = folded && items_bench_fold(POS_ITEM_DROPPED, &dropped, sizeof dropped);
        folded = folded && items_bench_fold(POS_GROUP_DROPPED, &group, sizeof group);
    }
    return folded;
}

static bool fold_both(bool twice_each, bool twice_ends, bool with_ends) {
    if (!items_bench_open() || !fold_each(twice_each)) return false;
    return !with_ends || fold_ends(twice_ends);
}

static void t_every_state_fact_applied_twice_gives_the_bytes_of_once(ctest_t *test) {
    CHECK(test, fold_both(false, false, false));
    memcpy(&once, items_bench_menu(), sizeof once);
    CHECK(test, fold_both(true, false, false));
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof once, &once, sizeof once);
    CHECK(test, fold_both(false, false, true));
    memcpy(&once, items_bench_menu(), sizeof once);
    CHECK(test, fold_both(false, true, true));
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof once, &once, sizeof once);
    CHECK_EQ_U64(test, once.n_items, 1);
}

CTEST_SUITE("items_fold",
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
    {"rejected_counts_and_saturates", t_rejected_counts_and_saturates},
    {"every_state_fact_applied_twice_gives_the_bytes_of_once",
     t_every_state_fact_applied_twice_gives_the_bytes_of_once})
