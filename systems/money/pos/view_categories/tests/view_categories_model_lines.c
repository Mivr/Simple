#include <stdbool.h>

#include "systems/money/pos/view_categories/tests/view_categories_model.h"

static void vcm_name(vcm_model *model, core_str_t name) {
    if (name.len == 0u) vcm_words(model, "(no name)");
    vcm_user(model, name);
}

void vcm_label(vcm_model *model, const items_category_info *info) {
    vcm_words(model, "category ");
    vcm_category_id(model, info->group);
    vcm_words(model, " (");
    vcm_name(model, info->name);
    vcm_words(model, ")");
}

static void vcm_counts(vcm_model *model, const items_category_info *info) {
    vcm_number(model, info->on_sale);
    vcm_words(model, " on sale, ");
    vcm_number(model, info->retired);
    vcm_words(model, " retired");
    if (info->deleted == 0u) return;
    vcm_words(model, ", ");
    vcm_number(model, info->deleted);
    vcm_words(model, " deleted on the POS");
}

static void vcm_defaults(vcm_model *model, const items_category_info *info) {
    if (info->tax_group == 0u && info->unit == 0u) {
        vcm_words(model, " | no defaults");
        return;
    }
    vcm_words(model, " | defaults: tax group ");
    vcm_number(model, info->tax_group);
    vcm_words(model, ", unit ");
    vcm_number(model, info->unit);
}

static void vcm_stand(vcm_model *model, const items_category_info *info) {
    if ((info->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_LOCAL)) == 0u) {
        vcm_words(model, " | stand -");
    } else if (info->stand == 0u) {
        vcm_words(model, " | no stand");
    } else {
        vcm_words(model, " | stand ");
        if (info->stand_name.len == 0u) vcm_number(model, info->stand);
        vcm_user(model, info->stand_name);
    }
}

static void vcm_sync(vcm_model *model, const items_category_info *info) {
    vcm_words(model, " | ");
    if (info->sync == ITEMS_SYNC_ON_POS) vcm_words(model, "on the POS");
    if (info->sync == ITEMS_SYNC_WAITING) vcm_words(model, "change waiting");
    if (info->sync == ITEMS_SYNC_NONE) vcm_words(model, "-");
    if (info->sync != ITEMS_SYNC_FAILED) return;
    vcm_words(model, "last change failed: ");
    vcm_reason(model, info->reason);
}

void vcm_category_line(vcm_model *model, const items_category_info *info) {
    vcm_category_id(model, info->group);
    vcm_words(model, " | ");
    vcm_name(model, info->name);
    vcm_words(model, " | ");
    vcm_counts(model, info);
    vcm_defaults(model, info);
    vcm_words(model, " | order ");
    if (info->order_known) vcm_signed(model, info->order);
    if (!info->order_known) vcm_words(model, "-");
    vcm_stand(model, info);
    vcm_sync(model, info);
    if (info->empty) vcm_words(model, " | empty");
    if ((info->name_flags & POS_FLAG_NAME_CUT) != 0u) vcm_words(model, " | name shortened");
}

void vcm_group_line(vcm_model *model, uint32_t group) {
    items_category_info info;
    if (items_category_describe(model->input.menu, group, &info)) vcm_category_line(model, &info);
}
