#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

int model_item_slot(const items_menu *menu, uint32_t key) {
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key == key) return slot;
    }
    return MODEL_NONE;
}

int model_pos_slot(const items_menu *menu, uint32_t pos_id) {
    for (int slot = 0; pos_id != 0 && slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && menu->items[slot].pos_id == pos_id) return slot;
    }
    return MODEL_NONE;
}

int model_change_slot(const items_menu *menu, uint32_t change) {
    for (int slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change == change) return slot;
    }
    return MODEL_NONE;
}

int model_change_of_key(const items_menu *menu, uint32_t key) {
    for (int slot = 0; key != 0 && slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].key == key) return slot;
    }
    return MODEL_NONE;
}

int model_group_slot(const items_menu *menu, uint32_t group) {
    for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group == group) return slot;
    }
    return MODEL_NONE;
}

int model_category_of_change(const items_menu *menu, uint32_t change) {
    for (int slot = 0; change != 0 && slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group != 0 && menu->categories.entries[slot].change == change) return slot;
    }
    return MODEL_NONE;
}

bool model_in_item(const items_item *item, uint32_t group) {
    unsigned count = item->n_groups < POS_ITEM_GROUPS ? item->n_groups : POS_ITEM_GROUPS;
    for (unsigned index = 0; index < count; index++) {
        if (item->groups[index] == group) return true;
    }
    return false;
}

bool model_group_gone(const items_menu *menu, uint32_t group) {
    int slot = group == 0 ? MODEL_NONE : model_group_slot(menu, group);
    return slot != MODEL_NONE && (menu->categories.entries[slot].flags & POS_CATEGORY_FLAG_GONE) != 0;
}

static void overlay_shown(const items_change *change, model_shown *shown, unsigned *forbid) {
    if ((change->mask & POS_FIELD_NAME) != 0) memcpy(shown->name, change->name, sizeof shown->name);
    if ((change->mask & POS_FIELD_PRICE) != 0) shown->price_cents = change->price_cents;
    if ((change->mask & POS_FIELD_GROUP) != 0) {
        memset(shown->groups, 0, sizeof shown->groups);
        shown->groups[0] = change->group;
        shown->n_groups = 1;
    }
    if ((change->mask & POS_FIELD_SALES) != 0) *forbid = change->forbid;
}

void model_shown_of(const items_item *item, const items_change *change, model_shown *shown) {
    bool overlay = change != NULL && (change->state == POS_STATE_WAITING || (item->flags & POS_FLAG_LOCAL) != 0);
    unsigned forbid = item->forbid;
    memset(shown, 0, sizeof *shown);
    shown->key = item->key;
    shown->price_cents = item->price_cents;
    memcpy(shown->name, item->name, sizeof shown->name);
    shown->n_groups = item->n_groups < POS_ITEM_GROUPS ? item->n_groups : POS_ITEM_GROUPS;
    memcpy(shown->groups, item->groups, sizeof shown->groups);
    if (overlay) overlay_shown(change, shown, &forbid);
    if (item->status == POS_STATUS_DELETED || (item->flags & POS_FLAG_GONE) != 0) shown->sale = MODEL_SALE_OFF;
    else shown->sale = forbid != 0 ? MODEL_SALE_RETIRED : MODEL_SALE_ON;
}

static bool meet(const model_shown *left, const model_shown *right) {
    for (unsigned first = 0; first < left->n_groups; first++) {
        for (unsigned second = 0; second < right->n_groups; second++) {
            if (left->groups[first] == right->groups[second]) return true;
        }
    }
    return false;
}

uint32_t model_clash(const items_menu *menu, const model_shown *wanted) {
    uint32_t best = 0;
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        int position = model_change_of_key(menu, item->key);
        model_shown shown;
        if (item->key == 0 || item->key == wanted->key) continue;
        model_shown_of(item, position == MODEL_NONE ? NULL : &menu->changes[position], &shown);
        if (shown.sale != MODEL_SALE_ON || !meet(&shown, wanted) || !model_same_name(shown.name, wanted->name, POS_NAME_BYTES)) continue;
        if (best == 0 || item->key < best) best = item->key;
    }
    return best;
}

void model_category_name(const items_menu *menu, int slot, char *name) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    bool wanted = (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0 ||
                  (entry->change != 0 && entry->state == POS_STATE_WAITING && (entry->mask & POS_CATEGORY_FIELD_NAME) != 0);
    memcpy(name, wanted ? entry->want_name : menu->groups[slot].name, POS_NAME_BYTES);
}

bool model_category_order(const items_menu *menu, int slot, int32_t *order) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    bool local = (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0;
    bool waiting = entry->change != 0 && entry->state == POS_STATE_WAITING && (entry->mask & POS_CATEGORY_FIELD_ORDER) != 0;
    if (waiting || (local && (entry->mask & POS_CATEGORY_FIELD_ORDER) != 0)) {
        *order = entry->want_order;
        return true;
    }
    *order = local ? 0 : entry->order;
    return local || (entry->flags & POS_CATEGORY_FLAG_LISTED) != 0;
}

uint32_t model_category_clash(const items_menu *menu, const char *name, int except) {
    uint32_t best = 0;
    char other[POS_NAME_BYTES];
    for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = menu->groups[slot].group;
        if (group == 0 || slot == except || (menu->categories.entries[slot].flags & POS_CATEGORY_FLAG_GONE) != 0) continue;
        model_category_name(menu, slot, other);
        if (model_same_name(other, name, POS_NAME_BYTES) && (best == 0 || group < best)) best = group;
    }
    return best;
}

static bool group_used(const items_menu *menu, uint32_t group) {
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && model_in_item(&menu->items[slot], group)) return true;
    }
    for (int slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].group == group) return true;
    }
    return false;
}

static bool goes_first(const items_menu *menu, int slot, int best) {
    bool gone = (menu->categories.entries[slot].flags & POS_CATEGORY_FLAG_GONE) != 0;
    bool best_gone = (menu->categories.entries[best].flags & POS_CATEGORY_FLAG_GONE) != 0;
    if (gone != best_gone) return gone;
    return menu->groups[slot].group < menu->groups[best].group;
}

int model_evictable_group(const items_menu *menu) {
    int best = MODEL_NONE;
    for (int slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        if (menu->groups[slot].group == 0 || entry->change != 0 || (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0) continue;
        if (group_used(menu, menu->groups[slot].group)) continue;
        if (best == MODEL_NONE || goes_first(menu, slot, best)) best = slot;
    }
    return best;
}
