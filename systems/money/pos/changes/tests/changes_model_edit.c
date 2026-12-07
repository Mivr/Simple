#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

typedef struct model_edit {
    pos_request_change request;
    int item;
    int change;
} model_edit;

static bool stray(const pos_request_change *request) {
    unsigned mask = request->mask;
    if ((mask & POS_FIELD_NAME) == 0 && !changes_model_zero(request->name, sizeof request->name)) return true;
    if ((mask & POS_FIELD_PRICE) == 0 && request->price_cents != 0) return true;
    if ((mask & POS_FIELD_GROUP) == 0 && request->group != 0) return true;
    return (mask & POS_FIELD_SALES) == 0 && request->forbid != 0;
}

static bool bad_command(const pos_request_change *request) {
    if (request->mask == 0 || (request->mask & ~(unsigned)POS_FIELDS_ALL) != 0 || request->forbid > 1) return true;
    return !changes_model_zero(request->reserved, sizeof request->reserved) || stray(request);
}

static bool same_as_shown(const items_menu *menu, const model_edit *edit) {
    const pos_request_change *request = &edit->request;
    int position = model_change_of_key(menu, request->key);
    model_shown shown;
    model_shown_of(&menu->items[edit->item], position == MODEL_NONE ? NULL : &menu->changes[position], &shown);
    if ((request->mask & POS_FIELD_NAME) != 0 && strncmp(shown.name, request->name, POS_NAME_BYTES) != 0) return false;
    if ((request->mask & POS_FIELD_PRICE) != 0 && shown.price_cents != request->price_cents) return false;
    if ((request->mask & POS_FIELD_GROUP) != 0 && (shown.n_groups != 1 || shown.groups[0] != request->group)) return false;
    return (request->mask & POS_FIELD_SALES) == 0 || (shown.sale == MODEL_SALE_RETIRED) == (request->forbid == 1);
}

static void merged_of(const items_menu *menu, const model_edit *edit, items_change *merged) {
    const pos_request_change *request = &edit->request;
    if (edit->change != MODEL_NONE) {
        *merged = menu->changes[edit->change];
    } else {
        memset(merged, 0, sizeof *merged);
        merged->change = menu->next_change == 0 ? 1u : menu->next_change;
        merged->key = request->key;
        merged->kind = POS_CHANGE_UPDATE;
    }
    merged->rev = merged->rev == UINT32_MAX ? UINT32_MAX : merged->rev + 1u;
    merged->state = POS_STATE_WAITING;
    merged->mask = (uint8_t)(merged->mask | request->mask);
    if ((request->mask & POS_FIELD_NAME) != 0) memcpy(merged->name, request->name, sizeof merged->name);
    if ((request->mask & POS_FIELD_PRICE) != 0) merged->price_cents = request->price_cents;
    if ((request->mask & POS_FIELD_GROUP) != 0) merged->group = request->group;
    if ((request->mask & POS_FIELD_SALES) != 0) merged->forbid = request->forbid;
}

static uint32_t edit_clash(const items_menu *menu, const model_edit *edit) {
    items_change merged;
    model_shown wanted;
    const pos_request_change *request = &edit->request;
    bool names = (request->mask & (POS_FIELD_NAME | POS_FIELD_GROUP)) != 0 || ((request->mask & POS_FIELD_SALES) != 0 && request->forbid == 0);
    if (!names) return 0;
    merged_of(menu, edit, &merged);
    model_shown_of(&menu->items[edit->item], &merged, &wanted);
    return wanted.sale == MODEL_SALE_ON ? model_clash(menu, &wanted) : 0u;
}

static unsigned value_problem(const items_menu *menu, const pos_request_change *request) {
    if ((request->mask & POS_FIELD_NAME) != 0 && !model_request_name_ok(request->name)) return POS_REJECT_BAD_NAME;
    if ((request->mask & POS_FIELD_PRICE) != 0 && (request->price_cents < 0 || request->price_cents > POS_PRICE_MAX_CENTS)) {
        return POS_REJECT_BAD_PRICE;
    }
    if ((request->mask & POS_FIELD_GROUP) == 0) return 0;
    if (request->group == 0 || model_group_slot(menu, request->group) == MODEL_NONE) return POS_REJECT_UNKNOWN_GROUP;
    return model_group_gone(menu, request->group) ? POS_REJECT_CATEGORY_GONE : 0u;
}

static unsigned change_room_problem(const items_menu *menu, const items_change *change) {
    if (change != NULL) return 0;
    return model_change_slot(menu, 0) == MODEL_NONE || menu->next_change == UINT32_MAX ? POS_REJECT_CHANGES_FULL : 0u;
}

static unsigned edit_problem(const items_menu *menu, const model_edit *edit, uint32_t *other) {
    const items_change *change = edit->change == MODEL_NONE ? NULL : &menu->changes[edit->change];
    unsigned problem = value_problem(menu, &edit->request);
    if (problem != 0) return problem;
    if ((change == NULL || change->state == POS_STATE_WAITING) && same_as_shown(menu, edit)) return POS_REJECT_NO_CHANGE;
    if (change != NULL && change->rev == UINT32_MAX) return POS_REJECT_CHANGES_FULL;
    *other = edit_clash(menu, edit);
    if (*other != 0) return POS_REJECT_DUPLICATE_NAME;
    return change_room_problem(menu, change);
}

static unsigned edit_gate(const items_menu *menu, const model_edit *edit) {
    if (bad_command(&edit->request)) return POS_REJECT_BAD_COMMAND;
    if (edit->item == MODEL_NONE) return POS_REJECT_UNKNOWN_ITEM;
    if (menu->items[edit->item].status == POS_STATUS_DELETED || (menu->items[edit->item].flags & POS_FLAG_GONE) != 0) {
        return POS_REJECT_NOT_ON_POS;
    }
    return 0;
}

static bool discards(const items_menu *menu, const model_edit *edit) {
    const items_change *change = edit->change == MODEL_NONE ? NULL : &menu->changes[edit->change];
    if (change == NULL || change->kind != POS_CHANGE_ADD || change->state != POS_STATE_FAILED) return false;
    return edit->request.mask == POS_FIELD_SALES && edit->request.forbid == 1;
}

static void emit_merged(const model_scene *scene, const model_edit *edit, pos_answered_products *answered) {
    items_change merged;
    pos_change_set set;
    pos_change_named named = {0};
    merged_of(scene->menu, edit, &merged);
    set = (pos_change_set){.change = merged.change, .rev = merged.rev, .key = merged.key, .price_cents = merged.price_cents,
                           .group = merged.group, .tax_group = merged.tax_group, .unit = merged.unit, .kind = merged.kind,
                           .mask = merged.mask, .forbid = merged.forbid};
    changes_model_push(scene->out, POS_CHANGE_SET, &set, sizeof set);
    answered->outcome = POS_OUTCOME_CHANGED;
    if ((edit->request.mask & POS_FIELD_NAME) == 0) return;
    named.change = merged.change;
    memcpy(named.name, merged.name, sizeof named.name);
    changes_model_push(scene->out, POS_CHANGE_NAMED, &named, sizeof named);
}

static void refuse_change(const model_scene *scene, const model_edit *edit, unsigned problem, pos_answered_products *answered) {
    pos_rejected rejected = {.reason = (uint8_t)problem, .key = edit->request.key, .other = answered->other,
                             .change = edit->change == MODEL_NONE ? 0 : scene->menu->changes[edit->change].change};
    model_rejection(scene, &rejected);
    answered->outcome = problem == POS_REJECT_NO_CHANGE ? POS_OUTCOME_UNCHANGED : POS_OUTCOME_REFUSED;
    answered->reason = (uint8_t)problem;
}

static void change_run(const model_scene *scene, model_edit *edit, pos_answered_products *answered) {
    const items_menu *menu = scene->menu;
    unsigned problem;
    edit->item = edit->request.key == 0 ? MODEL_NONE : model_item_slot(menu, edit->request.key);
    edit->change = model_change_of_key(menu, edit->request.key);
    problem = edit_gate(menu, edit);
    if (problem == 0 && discards(menu, edit)) {
        changes_model_push(scene->out, POS_ITEM_DROPPED, &(pos_key){.key = edit->request.key}, sizeof(pos_key));
        answered->outcome = POS_OUTCOME_DROPPED;
        return;
    }
    if (problem == 0) problem = edit_problem(menu, edit, &answered->other);
    if (problem == 0) emit_merged(scene, edit, answered);
    else refuse_change(scene, edit, problem, answered);
}

void model_change(const model_scene *scene, const pos_request_change *request) {
    static model_edit edit;
    pos_answered_products answered = {.call = *scene->call, .key = request->key, .group = request->group};
    edit.request = *request;
    change_run(scene, &edit, &answered);
    changes_model_push(scene->out, POS_ANSWERED_PRODUCTS, &answered, sizeof answered);
}
