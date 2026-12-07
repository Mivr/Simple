#include <string.h>

#include "systems/money/pos/view_products/tests/view_products_model.h"

static void vm_unused(vm_model *model, const char *field, uint32_t value) {
    vm_words(model, "no product on the POS uses ");
    vm_words(model, field);
    view_products_vm_number(model, value);
    vm_words(model, "; list_categories shows the values in use.");
}

static void vm_duplicate(vm_model *model) {
    items_view shown;
    if (!items_item_view(model->input.menu, model->input.answered->other, &shown)) {
        vm_words(model, "another product of that category already has that name.");
        return;
    }
    vm_product_id(model, shown.pos_id, shown.key);
    vm_words(model, " in ");
    if (shown.n_groups == 0u) vm_words(model, "no category");
    for (unsigned index = 0; index < shown.n_groups && index < 4u; index++) {
        if (index > 0u) vm_words(model, ", ");
        vm_group(model, shown.groups[index]);
    }
    vm_words(model, " already has that name.\n");
    vm_product_line(model, &shown);
}

static void vm_not_on_pos(vm_model *model) {
    items_view shown;
    if (!items_item_view(model->input.menu, model->input.answered->key, &shown)) {
        vm_words(model, "the product is not on the POS and cannot be changed here.");
        return;
    }
    vm_product_id(model, shown.pos_id, shown.key);
    vm_words(model, shown.sale == ITEMS_SALE_GONE ? " is gone from the POS" : " is deleted on the POS");
    vm_words(model, " and cannot be changed here.");
}

static bool vm_known(vm_model *model, uint8_t reason) {
    const pos_answered_products *answered = model->input.answered;
    if (reason == POS_REJECT_ITEMS_FULL) vm_words(model, "the catalog holds 512 products, the most it can.");
    else if (reason == POS_REJECT_CHANGES_FULL) vm_words(model, "256 changes are waiting or failed, the most the catalog holds; "
                                                                "get_product_change lists them.");
    else if (reason == POS_REJECT_BAD_NAME) vm_words(model, "the name is not valid text.");
    else if (reason == POS_REJECT_BAD_PRICE) vm_words(model, "the price must be from 0.00 to 1000.00 EUR.");
    else if (reason == POS_REJECT_UNKNOWN_ITEM) vm_words(model, "unknown product.");
    else if (reason == POS_REJECT_UNKNOWN_GROUP) vm_words(model, "unknown category.");
    else if (reason == POS_REJECT_UNKNOWN_TAX_GROUP) vm_unused(model, "tax group ", answered->tax_group);
    else if (reason == POS_REJECT_UNKNOWN_UNIT) vm_unused(model, "unit ", answered->unit);
    else return false;
    return true;
}

static bool vm_known_more(vm_model *model, uint8_t reason) {
    if (reason == POS_REJECT_NO_DEFAULTS) {
        vm_words(model, "no product of ");
        vm_group(model, model->input.answered->group);
        vm_words(model, " is on the POS to copy the tax group and unit from; give tax_group and unit ");
        vm_words(model, "(list_categories shows the values in use).");
    } else if (reason == POS_REJECT_DUPLICATE_NAME) {
        vm_duplicate(model);
    } else if (reason == POS_REJECT_NOT_ON_POS) {
        vm_not_on_pos(model);
    } else if (reason == POS_REJECT_CATEGORY_GONE) {
        vm_words(model, "category ");
        vm_category_id(model, model->input.answered->group);
        vm_words(model, " is gone from the POS.");
    } else {
        return false;
    }
    return true;
}

void vm_refusal(vm_model *model) {
    uint8_t reason = model->input.answered->reason;
    vm_words(model, "Refused: ");
    if (vm_known(model, reason) || vm_known_more(model, reason)) return;
    vm_words(model, "the catalog did not accept the request (reason ");
    view_products_vm_number(model, reason);
    vm_words(model, ").");
}
