#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static bool view_products_put_capacity(rows *builder, uint8_t reason) {
    if (reason == POS_REJECT_ITEMS_FULL) {
        rows_literal(builder, "the catalog holds ");
        rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, POS_ITEMS_CAP);
        rows_literal(builder, " products, the most it can.");
        return true;
    }
    if (reason != POS_REJECT_CHANGES_FULL) return false;
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, POS_CHANGES_CAP);
    rows_literal(builder, " changes are waiting or failed, the most the catalog holds; get_product_change lists them.");
    return true;
}

static bool view_products_put_plain(rows *builder, uint8_t reason) {
    if (reason == POS_REJECT_BAD_NAME) {
        rows_literal(builder, "the name is not valid text.");
    } else if (reason == POS_REJECT_BAD_PRICE) {
        rows_literal(builder, "the price must be from ");
        rows_cents(builder, VIEW_PRODUCTS_KEY_PRICE, 0);
        rows_literal(builder, " to ");
        words_put_euro(builder, VIEW_PRODUCTS_KEY_PRICE, POS_PRICE_MAX_CENTS);
        rows_literal(builder, ".");
    } else if (reason == POS_REJECT_UNKNOWN_ITEM) {
        rows_literal(builder, "unknown product.");
    } else if (reason == POS_REJECT_UNKNOWN_GROUP) {
        rows_literal(builder, "unknown category.");
    } else {
        return false;
    }
    return true;
}

static void view_products_put_unused(rows *builder, const char *field, uint32_t value) {
    rows_literal(builder, "no product on the POS uses ");
    rows_literal(builder, field);
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, value);
    rows_literal(builder, "; list_categories shows the values in use.");
}

static void view_products_put_no_defaults(rows *builder, const view_products_subject *subject) {
    rows_literal(builder, "no product of ");
    view_products_put_group(builder, subject->menu, subject->answered->group);
    rows_literal(builder, " is on the POS to copy the tax group and unit from; give tax_group and unit "
                          "(list_categories shows the values in use).");
}

static void view_products_put_duplicate(rows *builder, const view_products_subject *subject) {
    items_view shown;
    if (!items_item_view(subject->menu, subject->answered->other, &shown)) {
        rows_literal(builder, "another product of that category already has that name.");
        return;
    }
    view_products_put_product_id(builder, shown.pos_id, shown.key);
    rows_literal(builder, " in ");
    view_products_put_category(builder, subject->menu, &shown);
    rows_literal(builder, " already has that name.\n");
    view_products_put_product_line(builder, subject->menu, &shown);
}

static void view_products_put_not_on_pos(rows *builder, const view_products_subject *subject) {
    items_view shown;
    if (!items_item_view(subject->menu, subject->answered->key, &shown)) {
        rows_literal(builder, "the product is not on the POS and cannot be changed here.");
        return;
    }
    view_products_put_product_id(builder, shown.pos_id, shown.key);
    rows_literal(builder, shown.sale == ITEMS_SALE_GONE ? " is gone from the POS" : " is deleted on the POS");
    rows_literal(builder, " and cannot be changed here.");
}

static void view_products_put_gone(rows *builder, uint32_t group) {
    rows_literal(builder, "category ");
    view_products_put_category_id(builder, group);
    rows_literal(builder, " is gone from the POS.");
}

static bool view_products_put_subject(rows *builder, const view_products_subject *subject) {
    const pos_answered_products *answered = subject->answered;
    if (answered->reason == POS_REJECT_UNKNOWN_TAX_GROUP) {
        view_products_put_unused(builder, "tax group ", answered->tax_group);
    } else if (answered->reason == POS_REJECT_UNKNOWN_UNIT) {
        view_products_put_unused(builder, "unit ", answered->unit);
    } else if (answered->reason == POS_REJECT_NO_DEFAULTS) {
        view_products_put_no_defaults(builder, subject);
    } else if (answered->reason == POS_REJECT_DUPLICATE_NAME) {
        view_products_put_duplicate(builder, subject);
    } else if (answered->reason == POS_REJECT_NOT_ON_POS) {
        view_products_put_not_on_pos(builder, subject);
    } else if (answered->reason == POS_REJECT_CATEGORY_GONE) {
        view_products_put_gone(builder, answered->group);
    } else {
        return false;
    }
    return true;
}

void view_products_put_refusal(rows *builder, const view_products_subject *subject) {
    uint8_t reason = subject->answered->reason;
    if (view_products_put_capacity(builder, reason) || view_products_put_plain(builder, reason)) return;
    if (view_products_put_subject(builder, subject)) return;
    rows_literal(builder, "the catalog did not accept the request (reason ");
    rows_unsigned(builder, VIEW_PRODUCTS_KEY_NUMBER, reason);
    rows_literal(builder, ").");
}
