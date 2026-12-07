#include <string.h>

#include "systems/money/pos/changes/tests/changes_fuzz.h"

static void product_requests(void) {
    static pos_request_add add;
    static pos_request_add inside;
    static pos_request_change reprice;
    static pos_request_change rename;
    add = changes_bench_add("Боза", 300, BENCH_SOFT);
    inside = changes_bench_add("Бадеми", 450, BENCH_FIRST_LOCAL);
    reprice = bench_reprice(2, 220);
    rename = bench_rename(3, "Лимонада домашна");
    inside.tax_group = BENCH_TAX;
    inside.unit = BENCH_UNIT;
    changes_fuzz_require(bench_request_add(&add) != UINT32_MAX);
    changes_fuzz_require(bench_request(&reprice) != UINT32_MAX);
    changes_fuzz_require(bench_request(&rename) != UINT32_MAX);
    changes_fuzz_require(changes_bench_refused(3, 1, "Name is too long") != UINT32_MAX);
    changes_fuzz_require(bench_category_add("Ядки") != UINT32_MAX);
    changes_fuzz_require(bench_request_add(&inside) != UINT32_MAX);
}

static void apply(void) {
    static pos_request_category_change heading;
    heading = bench_category_rename(BENCH_HOT, "Топли");
    product_requests();
    changes_fuzz_require(bench_category_refused(1, 1, "Server error") != UINT32_MAX);
    changes_fuzz_require(bench_category_change(&heading) != UINT32_MAX);
}

static void fill_items(uint32_t count) {
    bench_image_clear();
    bench_image_group(BENCH_SOFT, "Безалкохолни");
    bench_image_group(BENCH_HOT, "Hot drinks");
    for (uint32_t pos_id = 1; pos_id <= count; pos_id++) bench_image_item(pos_id, pos_id % 2u == 0 ? BENCH_SOFT : BENCH_HOT);
}

static void fill_changes(void) {
    fill_items(POS_CHANGES_CAP + 1u);
    for (uint32_t change = 1; change <= POS_CHANGES_CAP; change++) {
        items_change *waiting = &changes_bench_image()->changes[change - 1u];
        waiting->change = change;
        waiting->rev = 1;
        waiting->key = change + 1u;
        waiting->price_cents = 999;
        waiting->kind = POS_CHANGE_UPDATE;
        waiting->state = POS_STATE_WAITING;
        waiting->mask = POS_FIELD_PRICE;
    }
    changes_bench_image()->n_changes = POS_CHANGES_CAP;
    changes_bench_image()->next_change = POS_CHANGES_CAP + 1u;
}

static void fill_groups(void) {
    items_category_entry *entry;
    bench_image_fill_groups(POS_GROUPS_CAP, 20, 30);
    bench_image_category_gone(30);
    entry = &changes_bench_image()->categories.entries[19];
    entry->change = 1;
    entry->rev = 1;
    entry->kind = POS_CHANGE_UPDATE;
    entry->state = POS_STATE_WAITING;
    entry->mask = POS_CATEGORY_FIELD_NAME;
    changes_bench_copy(entry->want_name, sizeof entry->want_name, "Сирена");
    changes_bench_image()->categories.n_changes = 1;
    changes_bench_image()->categories.next_change = 2;
}

static void worn_revs(items_menu *menu) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0) menu->changes[slot].rev = UINT32_MAX;
    }
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->categories.entries[slot].change != 0) menu->categories.entries[slot].rev = UINT32_MAX;
    }
}

void fuzz_seed(items_menu *menu, unsigned variant) {
    if (variant % FUZZ_VARIANTS == 0 || variant % FUZZ_VARIANTS == 4u) {
        changes_fuzz_require(bench_open_listed());
        apply();
        memcpy(menu, bench_menu(), sizeof *menu);
        if (variant % FUZZ_VARIANTS == 4u) worn_revs(menu);
        return;
    }
    if (variant % FUZZ_VARIANTS == 1u) {
        fill_groups();
    } else if (variant % FUZZ_VARIANTS == 2u) {
        fill_items(POS_ITEMS_CAP);
        bench_image_gone(POS_ITEMS_CAP - 1u);
    } else {
        fill_changes();
    }
    memcpy(menu, changes_bench_image(), sizeof *menu);
}
