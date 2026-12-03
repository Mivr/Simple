#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

static bool referenced(const items_menu *menu, uint32_t group) {
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && model_in_item(&menu->items[slot], group)) return true;
    }
    for (int slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].group == group) return true;
    }
    return false;
}

static int evictable(const items_menu *menu) {
    int best = MODEL_NONE;
    for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        bool gone = (entry->flags & POS_CATEGORY_FLAG_GONE) != 0;
        bool best_gone = best != MODEL_NONE && (menu->categories.entries[best].flags & POS_CATEGORY_FLAG_GONE) != 0;
        if (menu->groups[slot].group == 0 || entry->change != 0 || (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0) continue;
        if (referenced(menu, menu->groups[slot].group)) continue;
        if (best == MODEL_NONE || (gone && !best_gone) || (gone == best_gone && menu->groups[slot].group < menu->groups[best].group)) {
            best = slot;
        }
    }
    return best;
}

static bool add_bad(const pos_request_category_add *add) {
    unsigned mask = add->mask;
    if ((mask & POS_CATEGORY_FIELD_NAME) == 0 || (mask & ~(unsigned)POS_CATEGORY_FIELDS_ALL) != 0) return true;
    return !model_zero(add->reserved, sizeof add->reserved) || ((mask & POS_CATEGORY_FIELD_ORDER) == 0 && add->order != 0);
}

static unsigned add_problem(const items_menu *menu, const pos_request_category_add *add, uint32_t *other, int *evict) {
    uint32_t key = menu->categories.next_key == 0 ? 1u : menu->categories.next_key;
    *evict = MODEL_NONE;
    if (add_bad(add)) return POS_REJECT_BAD_COMMAND;
    if (!model_request_name_ok(add->name)) return POS_REJECT_BAD_NAME;
    if (add->order > POS_CATEGORY_ORDER_MAX) return POS_REJECT_BAD_ORDER;
    *other = model_category_clash(menu, add->name, MODEL_NONE);
    if (*other != 0) return POS_REJECT_DUPLICATE_NAME;
    if (key > 0x7FFFFFFFu || menu->categories.next_change == UINT32_MAX) return POS_REJECT_GROUPS_FULL;
    if (model_group_slot(menu, 0) != MODEL_NONE) return 0;
    *evict = evictable(menu);
    return *evict == MODEL_NONE ? POS_REJECT_GROUPS_FULL : 0u;
}

static void answer_categories(const model_scene *scene, pos_answered_categories *answered, unsigned problem, uint32_t other) {
    answered->call = *scene->call;
    answered->other = other;
    if (problem != 0) {
        answered->outcome = problem == POS_REJECT_NO_CHANGE ? POS_OUTCOME_UNCHANGED : POS_OUTCOME_REFUSED;
        answered->reason = (uint8_t)problem;
    }
    model_push(scene->out, POS_ANSWERED_CATEGORIES, answered, sizeof *answered);
}

void model_category_add(const model_scene *scene, const pos_request_category_add *add) {
    const items_menu *menu = scene->menu;
    pos_answered_categories answered = {0};
    uint32_t other = 0;
    int evict;
    unsigned problem = add_problem(menu, add, &other, &evict);
    pos_category_change_set set = {.change = menu->categories.next_change == 0 ? 1u : menu->categories.next_change, .rev = 1,
                                   .group = POS_GROUP_LOCAL + (menu->categories.next_key == 0 ? 1u : menu->categories.next_key),
                                   .order = (uint16_t)add->order, .kind = POS_CHANGE_ADD, .mask = add->mask};
    if (problem != 0) {
        model_rejection(scene, &(pos_rejected){.reason = (uint8_t)problem, .other = other});
    } else {
        if (evict != MODEL_NONE) model_push(scene->out, POS_GROUP_DROPPED, &(pos_group_id){.group = menu->groups[evict].group}, sizeof(pos_group_id));
        memcpy(set.name, add->name, sizeof set.name);
        model_push(scene->out, POS_CATEGORY_CHANGE_SET, &set, sizeof set);
        answered.outcome = POS_OUTCOME_CHANGED;
        answered.group = set.group;
    }
    answer_categories(scene, &answered, problem, other);
}

typedef struct {
    pos_request_category_change request;
    int slot;
} model_category_edit;

static bool change_bad(const pos_request_category_change *request) {
    unsigned mask = request->mask;
    if (mask == 0 || (mask & ~(unsigned)POS_CATEGORY_FIELDS_ALL) != 0 || request->reserved != 0) return true;
    if ((mask & POS_CATEGORY_FIELD_NAME) == 0 && !model_zero(request->name, sizeof request->name)) return true;
    return (mask & POS_CATEGORY_FIELD_ORDER) == 0 && request->order != 0;
}

static unsigned change_gate(const items_menu *menu, const model_category_edit *edit) {
    const pos_request_category_change *request = &edit->request;
    if (change_bad(request)) return POS_REJECT_BAD_COMMAND;
    if (edit->slot == MODEL_NONE) return POS_REJECT_UNKNOWN_GROUP;
    if ((menu->categories.entries[edit->slot].flags & POS_CATEGORY_FLAG_GONE) != 0) return POS_REJECT_CATEGORY_GONE;
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0 && !model_request_name_ok(request->name)) return POS_REJECT_BAD_NAME;
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) != 0 && request->order > POS_CATEGORY_ORDER_MAX) return POS_REJECT_BAD_ORDER;
    return 0;
}

static unsigned merged_mask(const items_category_entry *entry, const pos_request_category_change *request) {
    return (entry->change != 0 ? entry->mask : 0u) | request->mask;
}

static unsigned lock_problem(const items_menu *menu, const model_category_edit *edit) {
    const items_category_entry *entry = &menu->categories.entries[edit->slot];
    if ((entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0) return 0;
    if ((entry->flags & POS_CATEGORY_FLAG_EXTRAS) != 0) return POS_REJECT_CATEGORY_LOCKED;
    if ((menu->groups[edit->slot].flags & POS_FLAG_NAME_CUT) == 0) return 0;
    return (merged_mask(entry, &edit->request) & POS_CATEGORY_FIELD_NAME) == 0 ? POS_REJECT_CATEGORY_NAME_CUT : 0u;
}

static bool same_category(const items_menu *menu, const model_category_edit *edit) {
    const pos_request_category_change *request = &edit->request;
    char name[POS_NAME_BYTES];
    int32_t order;
    bool known;
    model_category_name(menu, edit->slot, name);
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0 && strncmp(name, request->name, POS_NAME_BYTES) != 0) return false;
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) == 0) return true;
    known = model_category_order(menu, edit->slot, &order);
    return known && order == (int32_t)request->order;
}

static unsigned change_problem(const items_menu *menu, const model_category_edit *edit, uint32_t *other) {
    const items_category_entry *entry = &menu->categories.entries[edit->slot];
    unsigned problem = lock_problem(menu, edit);
    if (problem != 0) return problem;
    if ((entry->change == 0 || entry->state == POS_STATE_WAITING) && same_category(menu, edit)) return POS_REJECT_NO_CHANGE;
    if (entry->change != 0 && entry->rev == UINT32_MAX) return POS_REJECT_CHANGES_FULL;
    if ((edit->request.mask & POS_CATEGORY_FIELD_NAME) != 0) *other = model_category_clash(menu, edit->request.name, edit->slot);
    if (*other != 0) return POS_REJECT_DUPLICATE_NAME;
    return entry->change == 0 && menu->categories.next_change == UINT32_MAX ? POS_REJECT_CHANGES_FULL : 0u;
}

static void emit_category_change(const model_scene *scene, const model_category_edit *edit) {
    const items_category_entry *entry = &scene->menu->categories.entries[edit->slot];
    bool open = entry->change != 0;
    pos_category_change_set set = {.change = open ? entry->change : (scene->menu->categories.next_change == 0 ? 1u : scene->menu->categories.next_change),
                                   .rev = open ? entry->rev + 1u : 1u, .group = scene->menu->groups[edit->slot].group,
                                   .order = open ? entry->want_order : 0, .kind = open ? entry->kind : (uint8_t)POS_CHANGE_UPDATE,
                                   .mask = (uint8_t)merged_mask(entry, &edit->request)};
    if (open) memcpy(set.name, entry->want_name, sizeof set.name);
    if ((edit->request.mask & POS_CATEGORY_FIELD_NAME) != 0) memcpy(set.name, edit->request.name, sizeof set.name);
    if ((edit->request.mask & POS_CATEGORY_FIELD_ORDER) != 0) set.order = edit->request.order;
    model_push(scene->out, POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

void model_category_change(const model_scene *scene, const pos_request_category_change *request) {
    const items_menu *menu = scene->menu;
    model_category_edit edit = {.request = *request, .slot = request->group == 0 ? MODEL_NONE : model_group_slot(menu, request->group)};
    pos_answered_categories answered = {.group = request->group};
    uint32_t other = 0;
    unsigned problem = change_gate(menu, &edit);
    if (problem == 0) problem = change_problem(menu, &edit, &other);
    if (problem != 0) {
        pos_rejected rejected = {.reason = (uint8_t)problem, .other = other != 0 ? other : request->group,
                                 .change = edit.slot == MODEL_NONE ? 0 : menu->categories.entries[edit.slot].change};
        model_rejection(scene, &rejected);
        other = rejected.other;
    } else {
        emit_category_change(scene, &edit);
        answered.outcome = POS_OUTCOME_CHANGED;
    }
    answer_categories(scene, &answered, problem, other);
}

static unsigned discard_problem(const items_menu *menu, const pos_request_category_discard *discard, int slot, uint32_t *key) {
    const items_category_entry *entry = slot == MODEL_NONE ? NULL : &menu->categories.entries[slot];
    if (discard->group == 0 || discard->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (entry == NULL) return POS_REJECT_UNKNOWN_GROUP;
    if ((entry->flags & POS_CATEGORY_FLAG_LOCAL) == 0 || entry->change == 0) return POS_REJECT_NOT_DISCARDABLE;
    if (entry->kind != POS_CHANGE_ADD || entry->state != POS_STATE_FAILED) return POS_REJECT_NOT_DISCARDABLE;
    for (int index = 0; index < POS_CHANGES_CAP; index++) {
        const items_change *change = &menu->changes[index];
        if (change->change != 0 && change->group == discard->group && (*key == 0 || change->key < *key)) *key = change->key;
    }
    return *key != 0 ? POS_REJECT_CATEGORY_IN_USE : 0u;
}

void model_category_discard(const model_scene *scene, const pos_request_category_discard *discard) {
    const items_menu *menu = scene->menu;
    int slot = discard->group == 0 ? MODEL_NONE : model_group_slot(menu, discard->group);
    pos_answered_categories answered = {.group = discard->group};
    uint32_t key = 0;
    unsigned problem = discard_problem(menu, discard, slot, &key);
    if (problem != 0) {
        pos_rejected rejected = {.reason = (uint8_t)problem, .other = discard->group, .key = key,
                                 .change = slot == MODEL_NONE ? 0 : menu->categories.entries[slot].change};
        model_rejection(scene, &rejected);
    } else {
        model_push(scene->out, POS_CATEGORY_DROPPED, &(pos_group_id){.group = discard->group}, sizeof(pos_group_id));
        answered.outcome = POS_OUTCOME_DROPPED;
    }
    answer_categories(scene, &answered, problem, problem != 0 ? discard->group : 0u);
}
