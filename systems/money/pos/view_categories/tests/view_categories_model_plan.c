#include <string.h>

#include "systems/money/pos/view_categories/tests/view_categories_model.h"

static const char vcm_unavailable[] = "the catalog is not available";

static void vcm_broken(vcm_model *model) {
    model->used = 0;
    vcm_words(model, vcm_unavailable);
    model->is_error = true;
}

static bool vcm_allowed(uint16_t tool, uint8_t outcome) {
    if (tool == POS_TOOL_LIST_CATEGORIES) return outcome == POS_OUTCOME_READ;
    if (outcome == POS_OUTCOME_REFUSED) return true;
    if (tool == POS_TOOL_ADD_CATEGORY) return outcome == POS_OUTCOME_CHANGED;
    if (tool == POS_TOOL_UPDATE_CATEGORY) return outcome == POS_OUTCOME_CHANGED || outcome == POS_OUTCOME_UNCHANGED;
    return tool == POS_TOOL_REMOVE_CATEGORY && (outcome == POS_OUTCOME_DROPPED || outcome == POS_OUTCOME_NOT_REMOVABLE);
}

static bool vcm_is_category_tool(uint16_t tool) {
    return tool == POS_TOOL_LIST_CATEGORIES || (tool >= POS_TOOL_ADD_CATEGORY && tool <= POS_TOOL_REMOVE_CATEGORY);
}

static bool vcm_holds(const vcm_model *model) {
    const pos_answered_categories *answered = model->input.answered;
    items_category_info info;
    if (model->input.menu == NULL || !model->input.scratch || model->input.tail_bytes != 0u) return false;
    if (answered->outcome != POS_OUTCOME_NOT_REMOVABLE) return true;
    if (answered->reason < 1u || answered->reason > 4u) return false;
    return items_category_describe(model->input.menu, answered->group, &info);
}

static void vcm_writing(vcm_model *model, uint8_t outcome) {
    if (outcome == POS_OUTCOME_REFUSED && model->input.answered->reason == POS_REJECT_CATEGORY_IN_USE) {
        vcm_in_use(model);
    } else if (outcome == POS_OUTCOME_REFUSED) {
        vcm_refusal(model);
    } else if (outcome == POS_OUTCOME_NOT_REMOVABLE) {
        vcm_not_removable(model);
    } else if (outcome == POS_OUTCOME_DROPPED) {
        vcm_words(model, "Removed; the POS had refused to add it, so it never reached the POS.");
    } else {
        vcm_words(model, outcome == POS_OUTCOME_CHANGED ? "Requested; not yet on the POS.\n" : "Unchanged; the category already reads so.\n");
        vcm_group_line(model, model->input.answered->group);
    }
    model->is_error = outcome == POS_OUTCOME_REFUSED || outcome == POS_OUTCOME_NOT_REMOVABLE;
}

static void vcm_text(vcm_model *model) {
    if (model->input.tail_bytes == 0u) {
        vcm_broken(model);
        return;
    }
    vcm_put(model, (const char *)model->input.tail, model->input.tail_bytes);
    model->is_error = true;
}

void vcm_render(vcm_model *model, const vcm_input *input) {
    const pos_answered_categories *answered = input->answered;
    uint16_t tool = answered->call.ticket.tool;
    model->input = *input;
    model->used = 0;
    model->is_error = false;
    if (answered->text_bytes != input->tail_bytes || !vcm_is_category_tool(tool) || answered->outcome > POS_OUTCOME_NOT_REMOVABLE) {
        vcm_broken(model);
    } else if (answered->outcome == POS_OUTCOME_BAD_ARGUMENTS || answered->outcome == POS_OUTCOME_BROKEN) {
        vcm_text(model);
    } else if (!vcm_allowed(tool, answered->outcome) || !vcm_holds(model)) {
        vcm_broken(model);
    } else if (tool == POS_TOOL_LIST_CATEGORIES) {
        vcm_list(model);
    } else {
        vcm_writing(model, answered->outcome);
    }
}
