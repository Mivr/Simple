#include "systems/money/pos/view_categories/tests/view_categories_model.h"

static size_t vcm_listed(vcm_model *model) {
    size_t count = items_group_list(model->input.menu, model->ids, POS_GROUPS_CAP);
    size_t kept = 0;
    items_category_info info;
    for (size_t index = 0; index < count; index++) {
        if (!items_category_describe(model->input.menu, model->ids[index], &info)) continue;
        if ((info.flags & POS_CATEGORY_FLAG_GONE) != 0u) continue;
        model->ids[kept++] = model->ids[index];
    }
    return kept;
}

void vcm_list(vcm_model *model) {
    size_t count = vcm_listed(model);
    vcm_number(model, count);
    vcm_words(model, count == 1u ? " category." : " categories.");
    if (count == 0u && !items_menu_read(model->input.menu)) vcm_words(model, " The POS menu has not been read yet.");
    for (size_t index = 0; index < count; index++) {
        vcm_words(model, "\n");
        vcm_group_line(model, model->ids[index]);
    }
}
