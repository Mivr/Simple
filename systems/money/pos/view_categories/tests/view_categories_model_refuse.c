#include "systems/money/pos/view_categories/tests/view_categories_model.h"

static void vcm_category_words(vcm_model *model, uint32_t group) {
    vcm_words(model, "category ");
    vcm_category_id(model, group);
}

static bool vcm_subject(vcm_model *model, uint8_t reason, uint32_t group) {
    if (reason == POS_REJECT_DUPLICATE_NAME) {
        vcm_category_words(model, group);
        vcm_words(model, " already has that name.\n");
        vcm_group_line(model, group);
    } else if (reason == POS_REJECT_CATEGORY_LOCKED) {
        vcm_category_words(model, group);
        vcm_words(model, " has settings on the POS that a change sent from here would erase (a remark, a picture, accounting codes "
                         "or a stand); change it in the POS back office.");
    } else if (reason == POS_REJECT_CATEGORY_NAME_CUT) {
        vcm_words(model, "the POS name of ");
        vcm_category_words(model, group);
        vcm_words(model, " is longer than 56 bytes and a change sent from here would cut it; give a new name as well, or change it in "
                         "the POS back office.");
    } else if (reason == POS_REJECT_CATEGORY_GONE) {
        vcm_category_words(model, group);
        vcm_words(model, " is gone from the POS.");
    } else {
        return false;
    }
    return true;
}

static bool vcm_plain(vcm_model *model, uint8_t reason) {
    if (reason == POS_REJECT_GROUPS_FULL) vcm_words(model, "the catalog holds 64 categories, the most it can.");
    else if (reason == POS_REJECT_BAD_NAME) vcm_words(model, "the name is not valid text.");
    else if (reason == POS_REJECT_BAD_ORDER) vcm_words(model, "the order must be a whole number from 0 to 9999.");
    else if (reason == POS_REJECT_UNKNOWN_GROUP) vcm_words(model, "unknown category.");
    else return false;
    return true;
}

void vcm_refusal(vcm_model *model) {
    const pos_answered_categories *answered = model->input.answered;
    uint32_t group = answered->other != 0u ? answered->other : answered->group;
    vcm_words(model, "Refused: ");
    if (vcm_plain(model, answered->reason) || vcm_subject(model, answered->reason, group)) return;
    vcm_words(model, "the catalog did not accept the request (reason ");
    vcm_number(model, answered->reason);
    vcm_words(model, ").");
}
