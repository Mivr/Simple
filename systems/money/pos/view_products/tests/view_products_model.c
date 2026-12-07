#include "systems/money/pos/view_products/tests/view_products_model.h"

#include <string.h>

void view_products_vm_put(vm_model *model, const char *bytes, size_t length) {
    if (model->used + length > sizeof model->text) return;
    if (length > 0u) memcpy(model->text + model->used, bytes, length);
    model->used += length;
}

void vm_words(vm_model *model, const char *words) {
    view_products_vm_put(model, words, strlen(words));
}

void view_products_vm_number(vm_model *model, uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    while (count > 0u) view_products_vm_put(model, &digits[--count], 1);
}

void vm_amount(vm_model *model, int32_t cents) {
    int64_t magnitude = cents;
    if (magnitude < 0) {
        vm_words(model, "-");
        magnitude = -magnitude;
    }
    view_products_vm_number(model, (uint64_t)(magnitude / 100));
    vm_words(model, ".");
    view_products_vm_number(model, (uint64_t)(magnitude % 100 / 10));
    view_products_vm_number(model, (uint64_t)(magnitude % 10));
}

void vm_user(vm_model *model, core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        char shown = (byte < 0x20u || byte == 0x7Fu) ? ' ' : (char)byte;
        view_products_vm_put(model, &shown, 1);
    }
}

void vm_product_id(vm_model *model, uint32_t pos_id, uint32_t key) {
    if (pos_id != 0u) {
        view_products_vm_number(model, pos_id);
        return;
    }
    vm_words(model, "new-");
    view_products_vm_number(model, key);
}

void vm_category_id(vm_model *model, uint32_t group) {
    if (group < 0x80000000u) {
        view_products_vm_number(model, group);
        return;
    }
    vm_words(model, "new-");
    view_products_vm_number(model, group - 0x80000000u);
}

void vm_group(vm_model *model, uint32_t group) {
    core_str_t name = items_group_name(model->input.menu, group);
    if (name.len > 0u) {
        vm_user(model, name);
        return;
    }
    vm_words(model, "group ");
    view_products_vm_number(model, group);
}

void vm_reason(vm_model *model, core_str_t reason) {
    if (reason.len == 0u) {
        vm_words(model, "no reason given");
        return;
    }
    vm_user(model, reason);
}

static void vm_groups(vm_model *model, const items_view *shown) {
    unsigned count = shown->n_groups > 4u ? 4u : shown->n_groups;
    if (count == 0u) vm_words(model, "no category");
    for (unsigned index = 0; index < count; index++) {
        if (index > 0u) vm_words(model, ", ");
        vm_group(model, shown->groups[index]);
    }
}

static void vm_sync(vm_model *model, const items_view *shown) {
    if (shown->sync == ITEMS_SYNC_ON_POS) vm_words(model, "on the POS");
    if (shown->sync == ITEMS_SYNC_WAITING) vm_words(model, "change waiting");
    if (shown->sync == ITEMS_SYNC_NONE) vm_words(model, "-");
    if (shown->sync == ITEMS_SYNC_FAILED) {
        vm_words(model, "last change failed: ");
        vm_reason(model, shown->reason);
    }
}

void vm_product_line(vm_model *model, const items_view *shown) {
    const char *sale = "on sale";
    if (shown->sale == ITEMS_SALE_RETIRED) sale = "retired";
    if (shown->sale == ITEMS_SALE_DELETED) sale = "deleted on the POS";
    if (shown->sale == ITEMS_SALE_GONE) sale = "gone from the POS";
    vm_product_id(model, shown->pos_id, shown->key);
    vm_words(model, " | ");
    if (shown->name.len == 0u) vm_words(model, "(no name)");
    vm_user(model, shown->name);
    vm_words(model, " | ");
    vm_amount(model, shown->price_cents);
    vm_words(model, " EUR | ");
    vm_groups(model, shown);
    vm_words(model, " | ");
    vm_words(model, sale);
    vm_words(model, " | ");
    vm_sync(model, shown);
    if ((shown->flags & POS_FLAG_NAME_CUT) != 0u) vm_words(model, " | name shortened");
}

void vm_key_line(vm_model *model, uint32_t key) {
    items_view shown;
    if (items_item_view(model->input.menu, key, &shown)) vm_product_line(model, &shown);
}

static void vm_quoted(vm_model *model, const items_change_info *change) {
    vm_words(model, "name \"");
    vm_user(model, change->name);
    vm_words(model, "\"");
}

static void vm_price_of(vm_model *model, const items_change_info *change) {
    vm_amount(model, change->price_cents);
    vm_words(model, " EUR");
}

static void vm_addition(vm_model *model, const items_change_info *change) {
    vm_words(model, "add with ");
    vm_quoted(model, change);
    vm_words(model, ", category ");
    vm_group(model, change->group);
    vm_words(model, ", price ");
    vm_price_of(model, change);
    vm_words(model, ", tax group ");
    view_products_vm_number(model, change->tax_group);
    vm_words(model, ", unit ");
    view_products_vm_number(model, change->unit);
    vm_words(model, ", inventory number ");
    vm_user(model, change->inv);
    if (change->forbid != 0u) vm_words(model, ", off sale");
}

static bool vm_has(const items_change_info *change, unsigned part) {
    static const uint8_t masks[4] = {POS_FIELD_NAME, POS_FIELD_GROUP, POS_FIELD_PRICE, POS_FIELD_SALES};
    return (change->mask & masks[part]) != 0u;
}

static void vm_part(vm_model *model, const items_change_info *change, unsigned part) {
    if (part == 0u) vm_quoted(model, change);
    if (part == 1u) {
        vm_words(model, "category ");
        vm_group(model, change->group);
    }
    if (part == 2u) {
        vm_words(model, "price ");
        vm_price_of(model, change);
    }
    if (part == 3u) vm_words(model, change->forbid != 0u ? "off sale" : "back on sale");
}

void vm_requested(vm_model *model, const items_change_info *change) {
    unsigned shown = 0;
    if (change->kind == POS_CHANGE_ADD) {
        vm_addition(model, change);
        return;
    }
    for (unsigned part = 0; part < 4u; part++) {
        if (!vm_has(change, part)) continue;
        if (shown++ > 0u) vm_words(model, ", ");
        vm_part(model, change, part);
    }
}

bool view_products_vm_fits(const vm_model *model, size_t left_after) {
    size_t limit = left_after > 0u ? VM_BUDGET - VM_RESERVE : VM_BUDGET;
    return model->used <= limit;
}
