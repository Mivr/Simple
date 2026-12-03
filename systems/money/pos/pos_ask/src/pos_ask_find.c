#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

static uint32_t pos_ask_key_of(const pos_ask_run *run, uint64_t product) {
    if (product >= ARGTEXT_PRODUCT_KEY) return (uint32_t)(product - ARGTEXT_PRODUCT_KEY);
    return items_key_of_pos_id(run->menu, (uint32_t)product);
}

uint32_t pos_ask_find_product(const pos_ask_run *run, uint64_t product) {
    items_view shown;
    uint32_t key = pos_ask_key_of(run, product);
    if (key != 0u && items_item_view(run->menu, key, &shown)) return key;
    args_fail(run->reader, "unknown product_id; list_products shows the ids");
    return 0;
}

static uint32_t pos_ask_category_of_id(const pos_ask_run *run, uint64_t number) {
    items_group_info info;
    if (number == 0u || number > UINT32_MAX || items_group_is_local((uint32_t)number)) return 0;
    return items_group_describe(run->menu, (uint32_t)number, &info) ? (uint32_t)number : 0u;
}

static uint32_t pos_ask_category_number(const pos_ask_run *run, uint64_t number) {
    if (number >= ARGPICK_CATEGORY_KEY) return items_category_of_key(run->menu, (uint32_t)(number - ARGPICK_CATEGORY_KEY));
    return pos_ask_category_of_id(run, number);
}

uint32_t pos_ask_find_category(const pos_ask_run *run, const args_ref *category) {
    uint32_t group = items_group_by_name(run->menu, category->name);
    if (group == 0u) group = pos_ask_category_number(run, category->number);
    if (group != 0u) return group;
    args_fail(run->reader, "unknown category; list_categories shows them");
    return 0;
}
