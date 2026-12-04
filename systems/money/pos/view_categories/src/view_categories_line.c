#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

void view_categories_put_user(rows *builder, uint8_t key, core_str_t text) {
    rows_text_masked(builder, key, text, ROWS_MASK_SPACE);
}

void view_categories_put_number(rows *builder, uint64_t value) {
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, value);
}

void view_categories_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    view_categories_put_number(builder, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

void view_categories_put_price(rows *builder, int32_t cents) {
    rows_cents(builder, VIEW_CATEGORIES_KEY_PRICE, cents);
    rows_literal(builder, " EUR");
}

void view_categories_put_product_id(rows *builder, uint32_t pos_id, uint32_t key) {
    if (pos_id != 0u) {
        rows_unsigned(builder, VIEW_CATEGORIES_KEY_ID, pos_id);
        return;
    }
    rows_literal(builder, "new-");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_ID, key);
}

void view_categories_put_category_id(rows *builder, uint32_t group) {
    if (!items_group_is_local(group)) {
        rows_unsigned(builder, VIEW_CATEGORIES_KEY_ID, group);
        return;
    }
    rows_literal(builder, "new-");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_ID, group - POS_GROUP_LOCAL);
}

void view_categories_put_group(rows *builder, const items_menu *menu, uint32_t group) {
    core_str_t name = items_group_name(menu, group);
    if (name.len != 0u) {
        view_categories_put_user(builder, VIEW_CATEGORIES_KEY_GROUP, name);
        return;
    }
    rows_literal(builder, "group ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_GROUP, group);
}

static void view_categories_put_category(rows *builder, const items_menu *menu, const items_view *shown) {
    uint8_t count = shown->n_groups < POS_ITEM_GROUPS ? shown->n_groups : (uint8_t)POS_ITEM_GROUPS;
    if (count == 0u) rows_literal(builder, "no category");
    for (uint8_t index = 0; index < count; index++) {
        if (index > 0u) rows_literal(builder, ", ");
        view_categories_put_group(builder, menu, shown->groups[index]);
    }
}

void view_categories_put_reason(rows *builder, core_str_t reason) {
    if (reason.len == 0u) {
        rows_literal(builder, "no reason given");
        return;
    }
    view_categories_put_user(builder, VIEW_CATEGORIES_KEY_REASON, reason);
}

static const char *view_categories_sale_words(uint8_t sale) {
    if (sale == ITEMS_SALE_RETIRED) return "retired";
    if (sale == ITEMS_SALE_DELETED) return "deleted on the POS";
    if (sale == ITEMS_SALE_GONE) return "gone from the POS";
    return "on sale";
}

static void view_categories_put_sync(rows *builder, const items_view *shown) {
    if (shown->sync == ITEMS_SYNC_ON_POS) rows_literal(builder, "on the POS");
    if (shown->sync == ITEMS_SYNC_WAITING) rows_literal(builder, "change waiting");
    if (shown->sync == ITEMS_SYNC_NONE) rows_literal(builder, "-");
    if (shown->sync != ITEMS_SYNC_FAILED) return;
    rows_literal(builder, "last change failed: ");
    view_categories_put_reason(builder, shown->reason);
}

void view_categories_put_product_line(rows *builder, const items_menu *menu, const items_view *shown) {
    view_categories_put_product_id(builder, shown->pos_id, shown->key);
    rows_literal(builder, " | ");
    if (shown->name.len == 0u) rows_literal(builder, "(no name)");
    view_categories_put_user(builder, VIEW_CATEGORIES_KEY_NAME, shown->name);
    rows_literal(builder, " | ");
    view_categories_put_price(builder, shown->price_cents);
    rows_literal(builder, " | ");
    view_categories_put_category(builder, menu, shown);
    rows_literal(builder, " | ");
    rows_literal(builder, view_categories_sale_words(shown->sale));
    rows_literal(builder, " | ");
    view_categories_put_sync(builder, shown);
    if ((shown->flags & POS_FLAG_NAME_CUT) != 0u) rows_literal(builder, " | name shortened");
}

void view_categories_put_key_line(rows *builder, const items_menu *menu, uint32_t key) {
    items_view shown;
    if (items_item_view(menu, key, &shown)) view_categories_put_product_line(builder, menu, &shown);
}
