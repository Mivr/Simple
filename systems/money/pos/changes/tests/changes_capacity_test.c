#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static void fill_items(uint32_t count) {
    bench_image_clear();
    bench_image_group(BENCH_SOFT, "Безалкохолни");
    for (uint32_t pos_id = 1; pos_id <= count; pos_id++) bench_image_item(pos_id, BENCH_SOFT);
}

static bool seal(void) {
    return changes_bench_preset_image();
}

static uint8_t add_refusal(const char *name) {
    if (bench_category_add(name) != 1 || bench_kind(0) != POS_REJECTED) return 0;
    return bench_reason(0);
}

static void t_an_add_to_a_full_catalog_evicts_or_is_items_full(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    CHECK(test, changes_bench_open());
    fill_items(POS_ITEMS_CAP);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_request_add(&add), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_ITEMS_FULL);
    bench_image_gone(POS_ITEMS_CAP - 1u);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_request_add(&add), 3);
    CHECK_EQ_U64(test, bench_kind(0), POS_ITEM_DROPPED);
    CHECK_EQ_U64(test, bench_kind(1), POS_CHANGE_SET);
    CHECK_EQ_U64(test, bench_kind(2), POS_CHANGE_NAMED);
    CHECK_EQ_U64(test, bench_menu()->n_items, POS_ITEMS_CAP);
    CHECK(test, bench_named(POS_ITEMS_CAP + 1u, "Боза"));
}

static void t_a_full_key_counter_is_items_full(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    CHECK(test, changes_bench_open());
    fill_items(3);
    changes_bench_image()->next_key = UINT32_MAX;
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_request_add(&add), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_ITEMS_FULL);
}

static void fill_changes(uint32_t items, uint32_t changes) {
    fill_items(items);
    for (uint32_t key = 1; key <= changes; key++) {
        items_change *change = &changes_bench_image()->changes[key - 1u];
        change->change = key;
        change->rev = 1;
        change->key = key;
        change->price_cents = 999;
        change->kind = POS_CHANGE_UPDATE;
        change->state = POS_STATE_WAITING;
        change->mask = POS_FIELD_PRICE;
    }
    changes_bench_image()->n_changes = changes;
    changes_bench_image()->next_change = changes + 1u;
}

static void t_the_256th_change_fits_and_the_257th_is_changes_full(ctest_t *test) {
    pos_request_change reprice = bench_reprice(POS_CHANGES_CAP, 1000);
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    CHECK(test, changes_bench_open());
    fill_changes(POS_CHANGES_CAP + 1u, POS_CHANGES_CAP - 1u);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_SET);
    CHECK_EQ_U64(test, bench_menu()->n_changes, POS_CHANGES_CAP);
    reprice = bench_reprice(POS_CHANGES_CAP + 1u, 1000);
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(test, bench_rejected(0).change, 0);
    reprice = bench_reprice(3, 1000);
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CHANGE_SET);
    CHECK_EQ_U64(test, bench_request_add(&add), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CHANGES_FULL);
}

static void t_a_full_change_counter_is_changes_full(ctest_t *test) {
    pos_request_change reprice = bench_reprice(2, 999);
    CHECK(test, changes_bench_open());
    fill_items(3);
    changes_bench_image()->next_change = UINT32_MAX;
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_request(&reprice), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CHANGES_FULL);
}

static void t_the_64th_slot_fits_an_add_and_the_65th_is_groups_full(ctest_t *test) {
    CHECK(test, changes_bench_open());
    bench_image_fill_groups(POS_GROUPS_CAP - 1u, 0, 0);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(test, bench_menu()->n_groups, POS_GROUPS_CAP);
    CHECK_EQ_U64(test, add_refusal("Сирена"), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(test, bench_put_category_name(100, "Нова"), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(test, bench_rejected(0).other, 100);
    CHECK_EQ_U64(test, bench_rejected(0).pos_id, 100);
    CHECK_EQ_U64(test, bench_put_category_name(3, "Преименувана"), 1);
    CHECK_EQ_U64(test, bench_kind(0), POS_GROUP_SET);
}

static void t_an_add_evicts_a_gone_category_before_an_unreferenced_one(ctest_t *test) {
    CHECK(test, changes_bench_open());
    bench_image_fill_groups(POS_GROUPS_CAP, 20, 30);
    bench_image_category_gone(30);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 2);
    CHECK_EQ_U64(test, bench_group_of(0), 30);
    CHECK_EQ_U64(test, bench_kind(1), POS_CATEGORY_CHANGE_SET);
    CHECK_EQ_U64(test, bench_category_add("Сирена"), 2);
    CHECK_EQ_U64(test, bench_group_of(0), 20);
    CHECK_EQ_U64(test, add_refusal("Маслини"), POS_REJECT_GROUPS_FULL);
    CHECK_EQ_U64(test, bench_menu()->n_groups, POS_GROUPS_CAP);
}

static void t_a_gone_category_that_an_item_names_is_not_evicted(ctest_t *test) {
    CHECK(test, changes_bench_open());
    bench_image_fill_groups(POS_GROUPS_CAP, 20, 0);
    bench_image_category_gone(30);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 2);
    CHECK_EQ_U64(test, bench_group_of(0), 20);
}

static void t_eviction_never_takes_a_local_category_or_one_with_a_change(ctest_t *test) {
    pos_request_category_change rename = bench_category_rename(20, "Сирена");
    CHECK(test, changes_bench_open());
    bench_image_fill_groups(POS_GROUPS_CAP - 1u, 20, 30);
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_category_change(&rename), 1);
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    CHECK_EQ_U64(test, bench_put_category_name(100, "Нова"), 2);
    CHECK_EQ_U64(test, bench_group_of(0), 30);
    CHECK_EQ_U64(test, bench_put_category_name(101, "Друга"), 2);
    CHECK_EQ_U64(test, bench_group_of(0), 100);
    CHECK_EQ_U64(test, bench_put_category_name(102, "Трета"), 2);
    CHECK_EQ_U64(test, bench_group_of(0), 101);
    CHECK(test, bench_category_named(20, "Сирена"));
    CHECK(test, bench_category_named(BENCH_FIRST_LOCAL, "Ядки"));
}

static void t_the_key_counter_at_its_maximum_is_groups_full(ctest_t *test) {
    CHECK(test, bench_open_listed());
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->categories.next_key = 0x7FFFFFFFu;
    CHECK(test, seal());
    CHECK_EQ_U64(test, bench_category_add("Ядки"), 1);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->group, UINT32_MAX);
    CHECK_EQ_U64(test, items_category_of_key(bench_menu(), 0x7FFFFFFFu), UINT32_MAX);
    CHECK_EQ_U64(test, bench_menu()->categories.next_key, 0x80000000u);
    CHECK_EQ_U64(test, add_refusal("Сирена"), POS_REJECT_GROUPS_FULL);
}

static void t_the_change_counter_at_its_maximum_refuses_new_changes_only(ctest_t *test) {
    pos_request_category_change reorder = bench_category_reorder(BENCH_HOT, 9);
    CHECK(test, bench_open_listed());
    CHECK_EQ_U64(test, bench_category_change(&reorder), 1);
    memcpy(changes_bench_image(), bench_menu(), sizeof(items_menu));
    changes_bench_image()->categories.next_change = UINT32_MAX;
    CHECK(test, seal());
    CHECK_EQ_U64(test, add_refusal("Ядки"), POS_REJECT_GROUPS_FULL);
    reorder = bench_category_reorder(BENCH_HOT, 10);
    CHECK_EQ_U64(test, bench_category_change(&reorder), 1);
    CHECK_EQ_U64(test, bench_category_set_fact(0)->rev, 2);
    reorder = bench_category_reorder(BENCH_SOFT, 10);
    CHECK_EQ_U64(test, bench_category_change(&reorder), 1);
    CHECK_EQ_U64(test, bench_reason(0), POS_REJECT_CHANGES_FULL);
}

CTEST_SUITE("changes_capacity",
            {"an_add_to_a_full_catalog_evicts_or_is_items_full", t_an_add_to_a_full_catalog_evicts_or_is_items_full},
            {"a_full_key_counter_is_items_full", t_a_full_key_counter_is_items_full},
            {"the_256th_change_fits_and_the_257th_is_changes_full", t_the_256th_change_fits_and_the_257th_is_changes_full},
            {"a_full_change_counter_is_changes_full", t_a_full_change_counter_is_changes_full},
            {"the_64th_slot_fits_an_add_and_the_65th_is_groups_full", t_the_64th_slot_fits_an_add_and_the_65th_is_groups_full},
            {"an_add_evicts_a_gone_category_before_an_unreferenced_one",
             t_an_add_evicts_a_gone_category_before_an_unreferenced_one},
            {"a_gone_category_that_an_item_names_is_not_evicted", t_a_gone_category_that_an_item_names_is_not_evicted},
            {"eviction_never_takes_a_local_category_or_one_with_a_change",
             t_eviction_never_takes_a_local_category_or_one_with_a_change},
            {"the_key_counter_at_its_maximum_is_groups_full", t_the_key_counter_at_its_maximum_is_groups_full},
            {"the_change_counter_at_its_maximum_refuses_new_changes_only",
             t_the_change_counter_at_its_maximum_refuses_new_changes_only})
