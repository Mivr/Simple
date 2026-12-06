#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static void view_products_put_quoted_name(rows *builder, const items_change_info *change) {
    rows_literal(builder, "name \"");
    view_products_put_user(builder, VIEW_PRODUCTS_KEY_NAME, change->name);
    rows_literal(builder, "\"");
}

static void view_products_put_addition(rows *builder, const items_menu *menu, const items_change_info *change) {
    rows_literal(builder, "add with ");
    view_products_put_quoted_name(builder, change);
    rows_literal(builder, ", category ");
    view_products_put_group(builder, menu, change->group);
    rows_literal(builder, ", price ");
    words_put_euro(builder, VIEW_PRODUCTS_KEY_PRICE, change->price_cents);
    rows_literal(builder, ", tax group ");
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, change->tax_group);
    rows_literal(builder, ", unit ");
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, change->unit);
    rows_literal(builder, ", inventory number ");
    view_products_put_user(builder, VIEW_PRODUCTS_KEY_INVENTORY, change->inv);
    if (change->forbid != 0u) rows_literal(builder, ", off sale");
}

static void view_products_separate(rows *builder, bool *first) {
    if (!*first) rows_literal(builder, ", ");
    *first = false;
}

static void view_products_put_price_and_sales(rows *builder, const items_change_info *change, bool *first) {
    if ((change->mask & POS_FIELD_PRICE) != 0u) {
        view_products_separate(builder, first);
        rows_literal(builder, "price ");
        words_put_euro(builder, VIEW_PRODUCTS_KEY_PRICE, change->price_cents);
    }
    if ((change->mask & POS_FIELD_SALES) != 0u) {
        view_products_separate(builder, first);
        rows_literal(builder, change->forbid != 0u ? "off sale" : "back on sale");
    }
}

static void view_products_put_update(rows *builder, const items_menu *menu, const items_change_info *change) {
    bool first = true;
    if ((change->mask & POS_FIELD_NAME) != 0u) {
        view_products_separate(builder, &first);
        view_products_put_quoted_name(builder, change);
    }
    if ((change->mask & POS_FIELD_GROUP) != 0u) {
        view_products_separate(builder, &first);
        rows_literal(builder, "category ");
        view_products_put_group(builder, menu, change->group);
    }
    view_products_put_price_and_sales(builder, change, &first);
}

void view_products_put_requested(rows *builder, const items_menu *menu, const items_change_info *change) {
    if (change->kind == POS_CHANGE_ADD) {
        view_products_put_addition(builder, menu, change);
        return;
    }
    view_products_put_update(builder, menu, change);
}
