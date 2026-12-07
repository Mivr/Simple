#include <string.h>

#include "systems/money/pos/view_products/tests/view_products_model.h"

static const char vm_unavailable[] = "the catalog is not available";

static void vm_broken(vm_model *model) {
    model->used = 0;
    vm_words(model, vm_unavailable);
    model->is_error = true;
}

static bool vm_allowed(uint16_t tool, uint8_t outcome) {
    bool writes = tool >= POS_TOOL_ADD_PRODUCT && tool <= POS_TOOL_RESTORE_PRODUCT;
    if (tool == POS_TOOL_LIST_PRODUCTS || tool == POS_TOOL_GET_PRODUCT_CHANGE) return outcome == POS_OUTCOME_READ;
    if (!writes) return false;
    if (outcome == POS_OUTCOME_CHANGED || outcome == POS_OUTCOME_REFUSED) return true;
    if (outcome == POS_OUTCOME_UNCHANGED) return tool != POS_TOOL_ADD_PRODUCT;
    return outcome == POS_OUTCOME_DROPPED && tool == POS_TOOL_REMOVE_PRODUCT;
}

static bool vm_is_product_tool(uint16_t tool) {
    return tool <= POS_TOOL_GET_PRODUCT_CHANGE && tool != POS_TOOL_LIST_CATEGORIES;
}

static void vm_writing(vm_model *model, uint8_t outcome) {
    const pos_answered_products *answered = model->input.answered;
    if (outcome == POS_OUTCOME_REFUSED) {
        model->is_error = true;
        vm_refusal(model);
        return;
    }
    if (outcome == POS_OUTCOME_DROPPED) {
        vm_words(model, "Removed; the POS had refused to add it, so it never reached the POS.");
        return;
    }
    vm_words(model, outcome == POS_OUTCOME_CHANGED ? "Requested; not yet on the POS.\n" : "Unchanged; the product already reads so.\n");
    vm_key_line(model, answered->key);
}

static bool vm_holds(const vm_model *model) {
    const pos_answered_products *answered = model->input.answered;
    items_view shown;
    if (model->input.menu == NULL || !model->input.scratch) return false;
    if (answered->call.ticket.tool != POS_TOOL_LIST_PRODUCTS && model->input.tail_bytes != 0u) return false;
    if (answered->call.ticket.tool != POS_TOOL_GET_PRODUCT_CHANGE || answered->key == 0u) return true;
    return items_item_view(model->input.menu, answered->key, &shown);
}

static void vm_text(vm_model *model) {
    if (model->input.tail_bytes == 0u) {
        vm_broken(model);
        return;
    }
    view_products_vm_put(model, (const char *)model->input.tail, model->input.tail_bytes);
    model->is_error = true;
}

void view_products_vm_render(vm_model *model, const vm_input *input) {
    const pos_answered_products *answered = input->answered;
    uint16_t tool = answered->call.ticket.tool;
    model->input = *input;
    model->used = 0;
    model->is_error = false;
    if (answered->text_bytes != input->tail_bytes || !vm_is_product_tool(tool) || answered->outcome > POS_OUTCOME_DROPPED) {
        vm_broken(model);
    } else if (answered->outcome == POS_OUTCOME_BAD_ARGUMENTS || answered->outcome == POS_OUTCOME_BROKEN) {
        vm_text(model);
    } else if (!vm_allowed(tool, answered->outcome) || !vm_holds(model)) {
        vm_broken(model);
    } else if (tool == POS_TOOL_LIST_PRODUCTS) {
        vm_list(model);
    } else if (tool == POS_TOOL_GET_PRODUCT_CHANGE) {
        vm_change(model);
    } else {
        vm_writing(model, answered->outcome);
    }
}
