#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static bool fold_item(uint32_t key, uint32_t pos_id, int32_t price_cents) {
    pos_put_item put = bench_item(pos_id, 0, price_cents, BENCH_COCKTAILS);
    pos_item_set set;
    memcpy(&set, &put, sizeof set);
    set.key = key;
    set.pos_id = pos_id;
    return items_bench_fold(POS_ITEM_SET, &set, sizeof set);
}

static const items_item *item(uint32_t key) {
    static const items_item empty;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (items_bench_menu()->items[slot].key == key) return &items_bench_menu()->items[slot];
    }
    return &empty;
}

static bool fill_items(void) {
    for (uint32_t key = 1; key <= POS_ITEMS_CAP; key++) items_bench_image()->items[key - 1u].key = key;
    items_bench_image()->n_items = POS_ITEMS_CAP;
    return items_bench_preset_image();
}

static void t_change_set_of_an_add_creates_a_local_item(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, bench_change_set(6, 9, POS_CHANGE_ADD, POS_FIELDS_ALL));
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 1);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, 1);
    CHECK_EQ_U64(test, item(9)->flags, POS_FLAG_LOCAL);
    CHECK_EQ_U64(test, item(9)->pos_id, 0);
    CHECK_EQ_STR(test, item(9)->inv, "CLUB-9");
    CHECK_EQ_I64(test, item(9)->price_cents, 0);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].tax_group, 3);
    CHECK_EQ_U64(test, items_bench_menu()->next_change, 7);
    CHECK_EQ_U64(test, items_bench_menu()->next_key, 10);
}

static void t_change_set_again_keeps_the_name_and_clears_the_reason(ctest_t *test) {
    pos_change_set set = bench_change_fact(1, 1, POS_CHANGE_UPDATE, POS_FIELD_PRICE | POS_FIELD_NAME);
    CHECK(test, items_bench_open());
    CHECK(test, fold_item(1, BENCH_GIN, 650));
    CHECK(test, bench_change_set_fact(&set));
    CHECK(test, bench_change_named(1, "Джин тоник"));
    CHECK(test, bench_change_failed(1, 1, "Item is locked"));
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].state, POS_STATE_FAILED);
    CHECK_EQ_STR(test, items_bench_menu()->changes[0].reason, "Item is locked");
    set.rev = 2;
    CHECK(test, bench_change_set_fact(&set));
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].rev, 2);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].reason[0], 0);
    CHECK_EQ_STR(test, items_bench_menu()->changes[0].name, "Джин тоник");
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 1);
}

static void t_change_set_without_room_counts_unapplied(ctest_t *test) {
    CHECK(test, items_bench_open());
    for (uint32_t change = 1; change <= POS_CHANGES_CAP; change++) {
        items_bench_image()->changes[change - 1u] = (items_change){.change = change, .key = change, .rev = 1,
                                                             .kind = POS_CHANGE_UPDATE, .state = POS_STATE_WAITING};
    }
    items_bench_image()->n_changes = POS_CHANGES_CAP;
    CHECK(test, items_bench_preset_image());
    CHECK(test, bench_change_set(POS_CHANGES_CAP + 1u, 900, POS_CHANGE_UPDATE, POS_FIELD_PRICE));
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, POS_CHANGES_CAP);
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 1);
}

static void t_change_set_of_an_add_without_an_item_slot_counts_unapplied(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, fill_items());
    CHECK(test, bench_change_set(1, 600, POS_CHANGE_ADD, POS_FIELDS_ALL));
    CHECK_EQ_U64(test, items_bench_menu()->n_unapplied, 1);
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 0);
}

static void t_change_applied_done_copies_masked_fields_and_frees_the_change(ctest_t *test) {
    pos_item_named named = {.key = 1, .flags = POS_FLAG_NAME_CUT, .name = "Gin tonic with a very long name"};
    CHECK(test, items_bench_open());
    CHECK(test, fold_item(1, BENCH_GIN, 650));
    CHECK(test, items_bench_fold(POS_ITEM_NAMED, &named, sizeof named));
    memcpy(items_bench_image(), items_bench_menu(), sizeof *items_bench_image());
    items_bench_image()->items[0].flags = (uint8_t)(items_bench_image()->items[0].flags | POS_FLAG_GROUPS_CUT);
    CHECK(test, items_bench_preset_image());
    CHECK(test, bench_change_set(2, 1, POS_CHANGE_UPDATE, POS_FIELD_NAME | POS_FIELD_GROUP));
    CHECK(test, bench_change_named(2, "Джин"));
    CHECK(test, bench_change_applied(2, 1, BENCH_GIN, POS_APPLIED_DONE));
    CHECK_EQ_STR(test, item(1)->name, "Джин");
    CHECK_EQ_U64(test, item(1)->groups[0], BENCH_SOFT);
    CHECK_EQ_U64(test, item(1)->n_groups, 1);
    CHECK_EQ_I64(test, item(1)->price_cents, 650);
    CHECK_EQ_U64(test, item(1)->flags, POS_FLAG_PULLED);
    CHECK_EQ_U64(test, item(1)->last, ITEMS_LAST_APPLIED);
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 0);
}

static void t_change_applied_done_of_an_add_ends_local(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL));
    CHECK(test, bench_change_named(1, "Айрян"));
    CHECK(test, bench_change_applied(1, 1, 240, POS_APPLIED_DONE));
    CHECK_EQ_U64(test, item(1)->pos_id, 240);
    CHECK_EQ_U64(test, item(1)->flags, 0);
    CHECK_EQ_U64(test, item(1)->tax_group, 3);
    CHECK_EQ_U64(test, item(1)->unit, 4);
    CHECK_EQ_I64(test, item(1)->price_cents, 480);
    CHECK_EQ_STR(test, item(1)->name, "Айрян");
    CHECK_EQ_STR(test, item(1)->inv, "CLUB-1");
}

static void t_change_applied_still_waiting_turns_the_change_into_an_update(ctest_t *test) {
    CHECK(test, items_bench_open());
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL));
    CHECK(test, bench_change_applied(1, 1, 240, POS_APPLIED_STILL_WAITING));
    CHECK_EQ_U64(test, item(1)->pos_id, 240);
    CHECK_EQ_U64(test, item(1)->flags, POS_FLAG_LOCAL);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, items_bench_menu()->changes[0].state, POS_STATE_WAITING);
    CHECK_EQ_U64(test, items_bench_menu()->n_changes, 1);
}

static void t_change_facts_for_another_change_or_key_change_nothing(ctest_t *test) {
    static items_menu before;
    CHECK(test, items_bench_open());
    CHECK(test, bench_change_set(1, 1, POS_CHANGE_ADD, POS_FIELDS_ALL));
    memcpy(&before, items_bench_menu(), sizeof before);
    CHECK(test, bench_change_named(2, "Друго"));
    CHECK(test, bench_change_failed(2, 1, "Друго"));
    CHECK(test, bench_change_applied(1, 2, 240, POS_APPLIED_DONE));
    CHECK(test, bench_change_applied(2, 1, 240, POS_APPLIED_DONE));
    CHECK_EQ_MEM(test, items_bench_menu(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("items_fold_change",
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
    {"change_facts_for_another_change_or_key_change_nothing",
     t_change_facts_for_another_change_or_key_change_nothing})
