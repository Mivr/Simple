#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

static void reject_group(const model_scene *scene, unsigned reason, uint32_t group) {
    model_rejection(scene, &(pos_rejected){.reason = (uint8_t)reason, .other = group, .pos_id = group});
}

static unsigned name_problem(const pos_group *put) {
    if (put->group == 0 || put->group >= POS_GROUP_LOCAL || (put->flags & ~POS_FLAG_NAME_CUT) != 0) return POS_REJECT_BAD_COMMAND;
    if (!model_zero(put->reserved, sizeof put->reserved)) return POS_REJECT_BAD_COMMAND;
    return model_valid_text(put->name, POS_NAME_BYTES) ? 0u : POS_REJECT_BAD_NAME;
}

static int bind_slot(const items_menu *menu, const pos_group *put) {
    int best = MODEL_NONE;
    if ((put->flags & POS_FLAG_NAME_CUT) != 0 || model_group_slot(menu, put->group) != MODEL_NONE) return best;
    for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        bool local_add = (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0 && entry->change != 0 && entry->kind == POS_CHANGE_ADD;
        if (menu->groups[slot].group == 0 || !local_add || !model_same_name(entry->want_name, put->name, POS_NAME_BYTES)) continue;
        if (best == MODEL_NONE || entry->key < menu->categories.entries[best].key) best = slot;
    }
    return best;
}

static int lowest_evictable(const items_menu *menu) {
    int best = MODEL_NONE;
    for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        uint32_t group = menu->groups[slot].group;
        bool used = false;
        bool gone = (entry->flags & POS_CATEGORY_FLAG_GONE) != 0;
        bool best_gone = best != MODEL_NONE && (menu->categories.entries[best].flags & POS_CATEGORY_FLAG_GONE) != 0;
        if (group == 0 || entry->change != 0 || (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0) continue;
        for (int index = 0; index < POS_ITEMS_CAP; index++) used = used || (menu->items[index].key != 0 && model_in_item(&menu->items[index], group));
        for (int index = 0; index < POS_CHANGES_CAP; index++) used = used || (menu->changes[index].change != 0 && menu->changes[index].group == group);
        if (used) continue;
        if (best == MODEL_NONE || (gone && !best_gone) || (gone == best_gone && group < menu->groups[best].group)) best = slot;
    }
    return best;
}

static void store_name(const model_scene *scene, const pos_group *put) {
    const items_menu *menu = scene->menu;
    int slot = model_group_slot(menu, put->group);
    int evict;
    if (slot != MODEL_NONE && memcmp(&menu->groups[slot], put, sizeof *put) == 0) return;
    if (slot == MODEL_NONE && model_group_slot(menu, 0) == MODEL_NONE) {
        evict = lowest_evictable(menu);
        if (evict == MODEL_NONE) {
            reject_group(scene, POS_REJECT_GROUPS_FULL, put->group);
            return;
        }
        model_push(scene->out, POS_GROUP_DROPPED, &(pos_group_id){.group = menu->groups[evict].group}, sizeof(pos_group_id));
    }
    model_push(scene->out, POS_GROUP_SET, put, sizeof *put);
}

void model_name_put(const model_scene *scene, const pos_group *put) {
    const items_menu *menu = scene->menu;
    unsigned problem = name_problem(put);
    int bound;
    pos_category_applied applied = {.outcome = POS_APPLIED_STILL_WAITING, .pos_group = put->group};
    if (problem != 0) {
        reject_group(scene, problem, put->group);
        return;
    }
    bound = bind_slot(menu, put);
    if (bound == MODEL_NONE) {
        store_name(scene, put);
        return;
    }
    applied.change = menu->categories.entries[bound].change;
    applied.rev = menu->categories.entries[bound].rev;
    applied.group = menu->groups[bound].group;
    model_push(scene->out, POS_CATEGORY_APPLIED, &applied, sizeof applied);
    model_push(scene->out, POS_GROUP_SET, put, sizeof *put);
}

static void gone_run(const model_scene *scene, uint32_t above, uint32_t through, unsigned most) {
    const items_menu *menu = scene->menu;
    for (unsigned count = 0; count < most; count++) {
        int best = MODEL_NONE;
        for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
            uint32_t group = menu->groups[slot].group;
            unsigned flags = menu->categories.entries[slot].flags;
            if (group == 0 || group >= POS_GROUP_LOCAL || (flags & (POS_CATEGORY_FLAG_LOCAL | POS_CATEGORY_FLAG_GONE)) != 0) continue;
            if (group > above && group <= through && (best == MODEL_NONE || group < menu->groups[best].group)) best = slot;
        }
        if (best == MODEL_NONE) return;
        above = menu->groups[best].group;
        model_push(scene->out, POS_CATEGORY_GONE, &(pos_group_id){.group = above}, sizeof(pos_group_id));
    }
}

static bool listing_bad(const pos_put_category *put) {
    if (put->group == 0 || put->group >= POS_GROUP_LOCAL || put->prev_group >= POS_GROUP_LOCAL) return true;
    if (put->stand >= POS_GROUP_LOCAL || (put->flags & ~(POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT)) != 0) return true;
    if (!model_zero(put->reserved, sizeof put->reserved) || !model_valid_text(put->stand_name, POS_STAND_BYTES)) return true;
    return put->stand == 0 && put->stand_name[0] != 0;
}

static bool listing_differs(const items_category_entry *entry, const pos_put_category *put) {
    unsigned state = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    unsigned kept = entry->flags & (POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT);
    return state != POS_CATEGORY_FLAG_LISTED || entry->order != put->order || entry->stand != put->stand || kept != put->flags ||
           memcmp(entry->stand_name, put->stand_name, POS_STAND_BYTES) != 0;
}

static const char *blocked(const items_menu *menu, int slot, const pos_put_category *put) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    if (entry->change == 0 || entry->state != POS_STATE_WAITING || entry->kind != POS_CHANGE_UPDATE) return NULL;
    if ((put->flags & POS_CATEGORY_FLAG_EXTRAS) != 0) return "it now has POS settings a change from here would erase";
    if ((menu->groups[slot].flags & POS_FLAG_NAME_CUT) == 0 || (entry->mask & POS_CATEGORY_FIELD_NAME) != 0) return NULL;
    return "its POS name is too long to send back; give a new name too";
}

void model_listing(const model_scene *scene, const pos_put_category *put) {
    const items_menu *menu = scene->menu;
    pos_category_set set = {.group = put->group, .order = put->order, .stand = put->stand, .flags = put->flags};
    pos_failure failed = {0};
    const char *reason;
    int slot;
    if (listing_bad(put)) {
        reject_group(scene, POS_REJECT_BAD_COMMAND, put->group);
        return;
    }
    if (put->prev_group < put->group) gone_run(scene, put->prev_group, put->group - 1u, 6);
    slot = model_group_slot(menu, put->group);
    if (slot == MODEL_NONE) {
        reject_group(scene, POS_REJECT_UNKNOWN_GROUP, put->group);
        return;
    }
    memcpy(set.stand_name, put->stand_name, sizeof set.stand_name);
    if (listing_differs(&menu->categories.entries[slot], put)) model_push(scene->out, POS_CATEGORY_SET, &set, sizeof set);
    reason = blocked(menu, slot, put);
    if (reason == NULL) return;
    failed.change = menu->categories.entries[slot].change;
    failed.rev = menu->categories.entries[slot].rev;
    memcpy(failed.reason, reason, strlen(reason));
    model_push(scene->out, POS_CATEGORY_FAILED, &failed, sizeof failed);
}

void model_complete(const model_scene *scene, const pos_categories_complete *done) {
    if (done->count != 0) gone_run(scene, done->last_group, UINT32_MAX, 8);
}
