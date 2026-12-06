#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static void view_categories_put_name(rows *builder, core_str_t name) {
    if (name.len == 0u) rows_literal(builder, "(no name)");
    view_categories_put_user(builder, VIEW_CATEGORIES_KEY_GROUP, name);
}

void view_categories_put_label(rows *builder, const items_category_info *info) {
    rows_literal(builder, "category ");
    view_categories_put_category_id(builder, info->group);
    rows_literal(builder, " (");
    view_categories_put_name(builder, info->name);
    rows_literal(builder, ")");
}

static void view_categories_put_counts(rows *builder, const items_category_info *info) {
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, info->on_sale);
    rows_literal(builder, " on sale, ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, info->retired);
    rows_literal(builder, " retired");
    if (info->deleted == 0u) return;
    rows_literal(builder, ", ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, info->deleted);
    rows_literal(builder, " deleted on the POS");
}

static void view_categories_put_defaults(rows *builder, const items_category_info *info) {
    if (info->tax_group == 0u && info->unit == 0u) {
        rows_literal(builder, " | no defaults");
        return;
    }
    rows_literal(builder, " | defaults: tax group ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, info->tax_group);
    rows_literal(builder, ", unit ");
    rows_unsigned(builder, VIEW_CATEGORIES_KEY_NUMBER, info->unit);
}

static void view_categories_put_order(rows *builder, const items_category_info *info) {
    rows_literal(builder, " | order ");
    if (!info->order_known) {
        rows_literal(builder, "-");
        return;
    }
    rows_signed(builder, VIEW_CATEGORIES_KEY_ORDER, info->order);
}

static void view_categories_put_stand(rows *builder, const items_category_info *info) {
    bool known = (info->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_LOCAL)) != 0u;
    if (!known) {
        rows_literal(builder, " | stand -");
        return;
    }
    if (info->stand == 0u) {
        rows_literal(builder, " | no stand");
        return;
    }
    rows_literal(builder, " | stand ");
    if (info->stand_name.len == 0u) rows_unsigned(builder, VIEW_CATEGORIES_KEY_STAND, info->stand);
    view_categories_put_user(builder, VIEW_CATEGORIES_KEY_STAND, info->stand_name);
}

static void view_categories_put_sync(rows *builder, const items_category_info *info) {
    rows_literal(builder, " | ");
    if (info->sync == ITEMS_SYNC_ON_POS) rows_literal(builder, "on the POS");
    if (info->sync == ITEMS_SYNC_WAITING) rows_literal(builder, "change waiting");
    if (info->sync == ITEMS_SYNC_NONE) rows_literal(builder, "-");
    if (info->sync != ITEMS_SYNC_FAILED) return;
    rows_literal(builder, "last change failed: ");
    view_categories_put_reason(builder, info->reason);
}

void view_categories_put_category_line(rows *builder, const items_category_info *info) {
    view_categories_put_category_id(builder, info->group);
    rows_literal(builder, " | ");
    view_categories_put_name(builder, info->name);
    rows_literal(builder, " | ");
    view_categories_put_counts(builder, info);
    view_categories_put_defaults(builder, info);
    view_categories_put_order(builder, info);
    view_categories_put_stand(builder, info);
    view_categories_put_sync(builder, info);
    if (info->empty) rows_literal(builder, " | empty");
    if ((info->name_flags & POS_FLAG_NAME_CUT) != 0u) rows_literal(builder, " | name shortened");
}

void view_categories_put_group_line(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info info;
    if (items_category_describe(menu, group, &info)) view_categories_put_category_line(builder, &info);
}
