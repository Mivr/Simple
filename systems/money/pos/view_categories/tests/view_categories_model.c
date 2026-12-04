#include "systems/money/pos/view_categories/tests/view_categories_model.h"

#include <string.h>

void vcm_put(vcm_model *model, const char *bytes, size_t length) {
    if (model->used + length > sizeof model->text) return;
    if (length > 0u) memcpy(model->text + model->used, bytes, length);
    model->used += length;
}

void vcm_words(vcm_model *model, const char *words) {
    vcm_put(model, words, strlen(words));
}

void vcm_number(vcm_model *model, uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    while (count > 0u) vcm_put(model, &digits[--count], 1);
}

void vcm_signed(vcm_model *model, int32_t value) {
    int64_t magnitude = value;
    if (magnitude < 0) {
        vcm_words(model, "-");
        magnitude = -magnitude;
    }
    vcm_number(model, (uint64_t)magnitude);
}

void vcm_amount(vcm_model *model, int32_t cents) {
    int64_t magnitude = cents;
    if (magnitude < 0) {
        vcm_words(model, "-");
        magnitude = -magnitude;
    }
    vcm_number(model, (uint64_t)(magnitude / 100));
    vcm_words(model, ".");
    vcm_number(model, (uint64_t)(magnitude % 100 / 10));
    vcm_number(model, (uint64_t)(magnitude % 10));
}

void vcm_user(vcm_model *model, core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        char shown = (byte < 0x20u || byte == 0x7Fu) ? ' ' : (char)byte;
        vcm_put(model, &shown, 1);
    }
}

void vcm_product_id(vcm_model *model, uint32_t pos_id, uint32_t key) {
    if (pos_id != 0u) {
        vcm_number(model, pos_id);
        return;
    }
    vcm_words(model, "new-");
    vcm_number(model, key);
}

void vcm_category_id(vcm_model *model, uint32_t group) {
    if (group < 0x80000000u) {
        vcm_number(model, group);
        return;
    }
    vcm_words(model, "new-");
    vcm_number(model, group - 0x80000000u);
}

void vcm_group(vcm_model *model, uint32_t group) {
    core_str_t name = items_group_name(model->input.menu, group);
    if (name.len > 0u) {
        vcm_user(model, name);
        return;
    }
    vcm_words(model, "group ");
    vcm_number(model, group);
}

void vcm_reason(vcm_model *model, core_str_t reason) {
    if (reason.len == 0u) {
        vcm_words(model, "no reason given");
        return;
    }
    vcm_user(model, reason);
}

static void vcm_groups(vcm_model *model, const items_view *shown) {
    unsigned count = shown->n_groups > 4u ? 4u : shown->n_groups;
    if (count == 0u) vcm_words(model, "no category");
    for (unsigned index = 0; index < count; index++) {
        if (index > 0u) vcm_words(model, ", ");
        vcm_group(model, shown->groups[index]);
    }
}

static void vcm_sync(vcm_model *model, const items_view *shown) {
    if (shown->sync == ITEMS_SYNC_ON_POS) vcm_words(model, "on the POS");
    if (shown->sync == ITEMS_SYNC_WAITING) vcm_words(model, "change waiting");
    if (shown->sync == ITEMS_SYNC_NONE) vcm_words(model, "-");
    if (shown->sync == ITEMS_SYNC_FAILED) {
        vcm_words(model, "last change failed: ");
        vcm_reason(model, shown->reason);
    }
}

void vcm_product_line(vcm_model *model, const items_view *shown) {
    const char *sale = "on sale";
    if (shown->sale == ITEMS_SALE_RETIRED) sale = "retired";
    if (shown->sale == ITEMS_SALE_DELETED) sale = "deleted on the POS";
    if (shown->sale == ITEMS_SALE_GONE) sale = "gone from the POS";
    vcm_product_id(model, shown->pos_id, shown->key);
    vcm_words(model, " | ");
    if (shown->name.len == 0u) vcm_words(model, "(no name)");
    vcm_user(model, shown->name);
    vcm_words(model, " | ");
    vcm_amount(model, shown->price_cents);
    vcm_words(model, " EUR | ");
    vcm_groups(model, shown);
    vcm_words(model, " | ");
    vcm_words(model, sale);
    vcm_words(model, " | ");
    vcm_sync(model, shown);
    if ((shown->flags & POS_FLAG_NAME_CUT) != 0u) vcm_words(model, " | name shortened");
}

void vcm_key_line(vcm_model *model, uint32_t key) {
    items_view shown;
    if (items_item_view(model->input.menu, key, &shown)) vcm_product_line(model, &shown);
}

bool vcm_fits(const vcm_model *model, size_t left_after) {
    size_t limit = left_after > 0u ? VCM_BUDGET - VCM_RESERVE : VCM_BUDGET;
    return model->used <= limit;
}
