#include <stdio.h>
#include <string.h>

#include "systems/money/pos/changes/tests/changes_bench.h"

void bench_image_clear(void) {
    memset(changes_bench_image(), 0, sizeof(items_menu));
}

void bench_image_group(uint32_t group, const char *name) {
    items_menu *menu = changes_bench_image();
    uint32_t slot = menu->n_groups;
    menu->groups[slot].group = group;
    changes_bench_copy(menu->groups[slot].name, sizeof menu->groups[slot].name, name);
    menu->n_groups++;
}

void bench_image_item(uint32_t pos_id, uint32_t group) {
    items_menu *menu = changes_bench_image();
    items_item *item = &menu->items[menu->n_items];
    char inv[POS_INV_BYTES];
    memset(item, 0, sizeof *item);
    item->key = menu->n_items + 1u;
    item->pos_id = pos_id;
    item->price_cents = (int32_t)(100 + pos_id);
    item->tax_group = BENCH_TAX;
    item->unit = BENCH_UNIT;
    item->groups[0] = group;
    item->n_groups = group == 0 ? 0 : 1;
    item->flags = POS_FLAG_PULLED;
    (void)snprintf(inv, sizeof inv, "BAR-%u", (unsigned)pos_id);
    changes_bench_copy(item->inv, sizeof item->inv, inv);
    changes_bench_copy(item->name, sizeof item->name, "Артикул");
    menu->n_items++;
    menu->next_key = item->key + 1u;
}

void bench_image_gone(uint32_t key) {
    items_menu *menu = changes_bench_image();
    menu->items[key - 1u].flags = (uint8_t)(menu->items[key - 1u].flags | POS_FLAG_GONE);
}

void bench_image_category_gone(uint32_t group) {
    items_menu *menu = changes_bench_image();
    for (uint32_t slot = 0; slot < menu->n_groups; slot++) {
        if (menu->groups[slot].group == group) menu->categories.entries[slot].flags = POS_CATEGORY_FLAG_GONE;
    }
}

void bench_image_fill_groups(uint32_t count, uint32_t unreferenced_a, uint32_t unreferenced_b) {
    bench_image_clear();
    for (uint32_t group = 1; group <= count; group++) {
        bench_image_group(group, "Група");
        if (group != unreferenced_a && group != unreferenced_b) bench_image_item(group, group);
    }
}
