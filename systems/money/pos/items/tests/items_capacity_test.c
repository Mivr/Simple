#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static evtest_rc put_one(uint32_t pos_id) {
    static pos_put_item put;
    put = bench_item(pos_id, pos_id, 100 + (int32_t)pos_id, BENCH_SOFT);
    return bench_put_item(&put);
}

static void image_item(items_item *item, uint32_t pos_id) {
    memset(item, 0, sizeof *item);
    item->key = pos_id;
    item->pos_id = pos_id;
    item->price_cents = 100 + (int32_t)pos_id;
    item->tax_group = BENCH_TAX;
    item->unit = BENCH_UNIT;
    item->groups[0] = BENCH_SOFT;
    item->n_groups = 1;
    item->flags = POS_FLAG_PULLED;
    (void)snprintf(item->inv, sizeof item->inv, "BAR-%u", (unsigned)pos_id);
}

static bool fill_items(uint32_t count) {
    items_menu *image = items_bench_image();
    if (!items_bench_open()) return false;
    image->groups[0].group = BENCH_SOFT;
    bench_copy(image->groups[0].name, sizeof image->groups[0].name, "Безалкохолни");
    image->n_groups = 1;
    for (uint32_t pos_id = 1; pos_id <= count; pos_id++) image_item(&image->items[pos_id - 1u], pos_id);
    image->n_items = count;
    image->next_key = count + 1u;
    return items_bench_preset_image();
}

static void t_the_512th_item_fits_and_the_513th_is_items_full(ctest_t *test) {
    CHECK(test, fill_items(POS_ITEMS_CAP - 1u));
    CHECK_EQ_I64(test, put_one(POS_ITEMS_CAP), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_ITEM_SET);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, POS_ITEMS_CAP);
    CHECK_EQ_I64(test, put_one(POS_ITEMS_CAP + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, POS_REJECT_ITEMS_FULL);
    CHECK_EQ_U64(test, items_bench_rejected(0).command, POS_COMMAND_PUT_ITEM);
    CHECK_EQ_U64(test, items_bench_rejected(0).pos_id, POS_ITEMS_CAP + 1u);
    CHECK_EQ_U64(test, items_bench_rejected(0).key, 0);
    CHECK_EQ_I64(test, put_one(7), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
}

static void t_a_full_catalog_evicts_the_gone_item_with_the_lowest_key(ctest_t *test) {
    CHECK(test, fill_items(POS_ITEMS_CAP));
    CHECK_EQ_I64(test, bench_pull_complete(POS_ITEMS_CAP - 3u, 1), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 3);
    CHECK_EQ_I64(test, put_one(POS_ITEMS_CAP + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 2);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_ITEM_DROPPED);
    CHECK_EQ_U64(test, bench_key_of(0), POS_ITEMS_CAP - 2u);
    CHECK_EQ_U64(test, items_bench_kind(1), POS_ITEM_SET);
    CHECK_EQ_U64(test, items_bench_menu()->n_items, POS_ITEMS_CAP);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), POS_ITEMS_CAP - 2u), 0);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), POS_ITEMS_CAP + 1u), POS_ITEMS_CAP + 1u);
}

static void t_a_full_key_counter_is_items_full(ctest_t *test) {
    CHECK(test, fill_items(3));
    items_bench_image()->next_key = UINT32_MAX;
    CHECK(test, items_bench_preset_image());
    CHECK_EQ_I64(test, put_one(50), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, POS_REJECT_ITEMS_FULL);
    CHECK_EQ_U64(test, items_bench_rejected(0).pos_id, 50);
}

CTEST_SUITE("items_capacity",
    {"the_512th_item_fits_and_the_513th_is_items_full", t_the_512th_item_fits_and_the_513th_is_items_full},
    {"a_full_catalog_evicts_the_gone_item_with_the_lowest_key",
     t_a_full_catalog_evicts_the_gone_item_with_the_lowest_key},
    {"a_full_key_counter_is_items_full", t_a_full_key_counter_is_items_full})
