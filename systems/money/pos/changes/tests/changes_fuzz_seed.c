#include <string.h>

#include "systems/money/pos/changes/tests/changes_fuzz.h"

static void apply(void) {
    pos_request_add add = bench_add("Боза", 300, BENCH_SOFT);
    pos_request_add inside = bench_add("Бадеми", 450, BENCH_FIRST_LOCAL);
    pos_request_change reprice = bench_reprice(2, 220);
    pos_request_change rename = bench_rename(3, "Лимонада домашна");
    pos_request_category_change heading = bench_category_rename(BENCH_HOT, "Топли");
    inside.tax_group = BENCH_TAX;
    inside.unit = BENCH_UNIT;
    fuzz_require(bench_request_add(&add) != UINT32_MAX);
    fuzz_require(bench_request(&reprice) != UINT32_MAX);
    fuzz_require(bench_request(&rename) != UINT32_MAX);
    fuzz_require(bench_refused(3, 1, "Name is too long") != UINT32_MAX);
    fuzz_require(bench_category_add("Ядки") != UINT32_MAX);
    fuzz_require(bench_request_add(&inside) != UINT32_MAX);
    fuzz_require(bench_category_refused(1, 1, "Server error") != UINT32_MAX);
    fuzz_require(bench_category_change(&heading) != UINT32_MAX);
}

static void fill_items(uint32_t count) {
    bench_image_clear();
    bench_image_group(BENCH_SOFT, "Безалкохолни");
    bench_image_group(BENCH_HOT, "Hot drinks");
    for (uint32_t pos_id = 1; pos_id <= count; pos_id++) bench_image_item(pos_id, pos_id % 2u == 0 ? BENCH_SOFT : BENCH_HOT);
}

static void fill_changes(void) {
    fill_items(POS_CHANGES_CAP + 1u);
    for (uint32_t key = 1; key < POS_CHANGES_CAP; key++) {
        items_change *change = &bench_image()->changes[key - 1u];
        change->change = key;
        change->rev = 1;
        change->key = key;
        change->price_cents = 999;
        change->kind = POS_CHANGE_UPDATE;
        change->state = POS_STATE_WAITING;
        change->mask = POS_FIELD_PRICE;
    }
    bench_image()->n_changes = POS_CHANGES_CAP - 1u;
    bench_image()->next_change = POS_CHANGES_CAP;
}

void fuzz_seed(items_menu *menu, unsigned variant) {
    if (variant % 4u == 0) {
        fuzz_require(bench_open_listed());
        apply();
        memcpy(menu, bench_menu(), sizeof *menu);
        return;
    }
    if (variant % 4u == 1u) {
        bench_image_fill_groups(POS_GROUPS_CAP, 20, 30);
        bench_image_category_gone(30);
    } else if (variant % 4u == 2u) {
        fill_items(POS_ITEMS_CAP);
        bench_image_gone(POS_ITEMS_CAP - 1u);
    } else {
        fill_changes();
    }
    memcpy(menu, bench_image(), sizeof *menu);
}
