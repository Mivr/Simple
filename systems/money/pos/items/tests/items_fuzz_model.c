#include <string.h>

#include "systems/money/pos/items/tests/items_fuzz.h"

static uint32_t count_up(uint32_t count) {
    return count == UINT32_MAX ? count : count + 1u;
}

static uint32_t count_down(uint32_t count) {
    return count == 0 ? 0 : count - 1u;
}

void items_fuzz_model_reset(fuzz_model *model) {
    memset(model, 0, sizeof *model);
    model->exact = true;
}

static fuzz_item *item_of(fuzz_model *model, uint32_t key) {
    for (uint32_t index = 0; key != 0 && index < POS_ITEMS_CAP; index++) {
        if (model->items[index].key == key) return &model->items[index];
    }
    return NULL;
}

static fuzz_item *new_item(fuzz_model *model, uint32_t key) {
    fuzz_item *item = item_of(model, key);
    if (item != NULL) return item;
    for (uint32_t index = 0; index < POS_ITEMS_CAP; index++) {
        if (model->items[index].key != 0) continue;
        model->items[index].key = key;
        model->n_items = count_up(model->n_items);
        return &model->items[index];
    }
    return NULL;
}

static void set_item(fuzz_model *model, const pos_item_set *set) {
    bool in_range = set->n_groups <= POS_ITEM_GROUPS && set->status <= POS_STATUS_DELETED && set->forbid <= 1;
    if (set->key == 0) return;
    fuzz_item *item = in_range ? new_item(model, set->key) : NULL;
    if (item == NULL) {
        model->n_unapplied = count_up(model->n_unapplied);
        return;
    }
    item->pos_id = set->pos_id;
    item->gone = false;
    item->deleted = set->status == POS_STATUS_DELETED;
    item->retired = set->forbid != 0;
    uint32_t after = count_up(set->key);
    if (after > model->next_key) model->next_key = after;
}

static void key_fact(fuzz_model *model, uint16_t kind, const pos_key *fact) {
    fuzz_item *item = item_of(model, fact->key);
    if (kind == POS_ITEM_NAMED && item == NULL) model->n_unapplied = count_up(model->n_unapplied);
    if (item == NULL || kind == POS_ITEM_NAMED) return;
    if (kind == POS_ITEM_GONE) {
        item->gone = true;
        return;
    }
    memset(item, 0, sizeof *item);
    model->n_items = count_down(model->n_items);
}

static uint32_t *group_of(fuzz_model *model, uint32_t group) {
    for (uint32_t index = 0; index < POS_GROUPS_CAP; index++) {
        if (model->groups[index] == group) return &model->groups[index];
    }
    return NULL;
}

static void group_fact(fuzz_model *model, uint16_t kind, uint32_t group) {
    uint32_t *slot = group == 0 ? NULL : group_of(model, group);
    if (group == 0 || (kind == POS_GROUP_DROPPED && slot == NULL) || (kind == POS_GROUP_SET && slot != NULL)) return;
    if (kind == POS_GROUP_DROPPED) {
        *slot = 0;
        model->n_groups = count_down(model->n_groups);
        return;
    }
    slot = group_of(model, 0);
    if (slot == NULL) {
        model->n_unapplied = count_up(model->n_unapplied);
        return;
    }
    *slot = group;
    model->n_groups = count_up(model->n_groups);
}

static void item_fact(fuzz_model *model, uint16_t kind, const unsigned char *payload) {
    pos_item_set set;
    pos_key key;
    if (kind == POS_ITEM_SET) {
        memcpy(&set, payload, sizeof set);
        set_item(model, &set);
        return;
    }
    memcpy(&key, payload, sizeof key);
    key_fact(model, kind, &key);
}

void fuzz_model_apply(fuzz_model *model, uint16_t kind, const unsigned char *payload) {
    pos_group_id group;
    bool item = kind == POS_ITEM_SET || kind == POS_ITEM_NAMED || kind == POS_ITEM_GONE || kind == POS_ITEM_DROPPED;
    bool grouping = kind == POS_GROUP_SET || kind == POS_GROUP_DROPPED;
    if (item) {
        item_fact(model, kind, payload);
    } else if (grouping) {
        memcpy(&group, payload, sizeof group);
        group_fact(model, kind, group.group);
    } else if (kind == POS_REJECTED) {
        model->n_rejected = count_up(model->n_rejected);
    } else {
        model->exact = false;
    }
}

static uint8_t sale_of(const fuzz_item *item) {
    if (item->deleted) return ITEMS_SALE_DELETED;
    if (item->gone) return ITEMS_SALE_GONE;
    return item->retired ? ITEMS_SALE_RETIRED : ITEMS_SALE_ON;
}

static void check_item(const fuzz_item *item, const items_menu *menu) {
    items_view view;
    items_fuzz_require(items_item_view(menu, item->key, &view));
    items_fuzz_require(view.pos_id == item->pos_id && view.sale == sale_of(item));
}

void fuzz_model_check(const fuzz_model *model, const items_menu *menu) {
    items_group_info info;
    if (!model->exact) return;
    items_fuzz_require(menu->n_items == model->n_items && menu->n_groups == model->n_groups);
    items_fuzz_require(menu->n_unapplied == model->n_unapplied && menu->n_rejected == model->n_rejected);
    items_fuzz_require(menu->next_key == model->next_key && menu->n_changes == 0);
    for (uint32_t index = 0; index < POS_ITEMS_CAP; index++) {
        if (model->items[index].key != 0) check_item(&model->items[index], menu);
    }
    for (uint32_t index = 0; index < POS_GROUPS_CAP; index++) {
        if (model->groups[index] != 0) items_fuzz_require(items_group_describe(menu, model->groups[index], &info));
    }
}

void fuzz_counts_check(const items_menu *menu) {
    uint32_t items = 0, groups = 0, changes = 0;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) items += menu->items[slot].key != 0 ? 1u : 0u;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) groups += menu->groups[slot].group != 0 ? 1u : 0u;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) changes += menu->changes[slot].change != 0 ? 1u : 0u;
    items_fuzz_require(items == menu->n_items && groups == menu->n_groups && changes == menu->n_changes);
}

static uint32_t next_gone(const fuzz_model *model, uint32_t above, uint32_t through) {
    uint32_t best = POS_ITEMS_CAP;
    for (uint32_t index = 0; index < POS_ITEMS_CAP; index++) {
        const fuzz_item *item = &model->items[index];
        if (item->key == 0 || item->gone || item->pos_id <= above || item->pos_id > through) continue;
        if (best == POS_ITEMS_CAP || item->pos_id < model->items[best].pos_id) best = index;
    }
    return best;
}

uint32_t fuzz_model_gone_run(const fuzz_model *model, const uint32_t bounds[2], uint32_t most, uint32_t *keys) {
    uint32_t above = bounds[0], count = 0;
    while (count < most) {
        uint32_t index = next_gone(model, above, bounds[1]);
        if (index == POS_ITEMS_CAP) break;
        keys[count++] = model->items[index].key;
        above = model->items[index].pos_id;
    }
    return count;
}
