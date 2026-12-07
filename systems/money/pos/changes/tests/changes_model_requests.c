#include <stdio.h>
#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

typedef struct model_plan {
    unsigned problem;
    uint32_t other;
    uint32_t key;
    int evict;
    uint32_t tax_group;
    uint32_t unit;
} model_plan;

static bool on_pos(const items_item *item) {
    return item->key != 0 && item->pos_id != 0 && (item->flags & POS_FLAG_LOCAL) == 0;
}

static bool used(const items_menu *menu, uint32_t value, bool tax) {
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        if (on_pos(item) && (tax ? item->tax_group : item->unit) == value) return true;
    }
    return false;
}

static int default_source(const items_menu *menu, uint32_t group) {
    int best[2] = {MODEL_NONE, MODEL_NONE};
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        unsigned side = item->forbid != 0 ? 1u : 0u;
        if (!on_pos(item) || (item->flags & POS_FLAG_GONE) != 0 || item->status != POS_STATUS_NORMAL) continue;
        if (!model_in_item(item, group)) continue;
        if (best[side] == MODEL_NONE || item->pos_id > menu->items[best[side]].pos_id) best[side] = slot;
    }
    return best[0] != MODEL_NONE ? best[0] : best[1];
}

static unsigned add_defaults(const items_menu *menu, const pos_request_add *add, model_plan *plan) {
    int source;
    plan->tax_group = add->tax_group;
    plan->unit = add->unit;
    if (add->tax_group != 0 && add->unit != 0) return 0;
    source = default_source(menu, add->group);
    if (source == MODEL_NONE) return POS_REJECT_NO_DEFAULTS;
    if (add->tax_group == 0) plan->tax_group = menu->items[source].tax_group;
    if (add->unit == 0) plan->unit = menu->items[source].unit;
    return 0;
}

static unsigned add_checks(const items_menu *menu, const pos_request_add *add) {
    if (!model_request_name_ok(add->name)) return POS_REJECT_BAD_NAME;
    if (add->price_cents < 0 || add->price_cents > POS_PRICE_MAX_CENTS) return POS_REJECT_BAD_PRICE;
    if (add->group == 0 || model_group_slot(menu, add->group) == MODEL_NONE) return POS_REJECT_UNKNOWN_GROUP;
    return model_group_gone(menu, add->group) ? POS_REJECT_CATEGORY_GONE : 0u;
}

static unsigned add_values(const items_menu *menu, const pos_request_add *add, model_plan *plan) {
    unsigned problem = add_checks(menu, add);
    if (problem != 0) return problem;
    if (add->tax_group != 0 && !used(menu, add->tax_group, true)) return POS_REJECT_UNKNOWN_TAX_GROUP;
    if (add->unit != 0 && !used(menu, add->unit, false)) return POS_REJECT_UNKNOWN_UNIT;
    return add_defaults(menu, add, plan);
}

static uint32_t free_key(const items_menu *menu) {
    uint32_t key = menu->next_key == 0 ? 1u : menu->next_key;
    for (unsigned tries = 0; tries <= POS_ITEMS_CAP && key < UINT32_MAX; tries++, key++) {
        char inv[POS_INV_BYTES] = {0};
        bool taken = false;
        (void)snprintf(inv, sizeof inv, "CLUB-%u", (unsigned)key);
        for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
            const items_item *item = &menu->items[slot];
            taken = taken || (item->key != 0 && (item->flags & POS_FLAG_INV_CUT) == 0 && model_inv_same(item->inv, inv));
        }
        if (!taken) return key;
    }
    return 0;
}

static bool item_room(const items_menu *menu, int *evict) {
    uint32_t lowest = 0;
    *evict = MODEL_NONE;
    if (model_item_slot(menu, 0) != MODEL_NONE) return true;
    for (int slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        if ((item->flags & POS_FLAG_GONE) != 0 && (lowest == 0 || item->key < lowest)) {
            lowest = item->key;
            *evict = slot;
        }
    }
    return *evict != MODEL_NONE;
}

static void add_plan(const items_menu *menu, const pos_request_add *add, model_plan *plan) {
    model_shown wanted = {.n_groups = 1, .groups = {add->group}};
    plan->problem = add_values(menu, add, plan);
    if (plan->problem != 0) return;
    memcpy(wanted.name, add->name, sizeof wanted.name);
    plan->other = model_clash(menu, &wanted);
    if (plan->other != 0) plan->problem = POS_REJECT_DUPLICATE_NAME;
    if (plan->problem != 0) return;
    plan->key = free_key(menu);
    if (plan->key == 0 || !item_room(menu, &plan->evict)) plan->problem = POS_REJECT_ITEMS_FULL;
    else if (model_change_slot(menu, 0) == MODEL_NONE || menu->next_change == UINT32_MAX) plan->problem = POS_REJECT_CHANGES_FULL;
}

static void answer_products(const model_scene *scene, const pos_answered_products *seed) {
    pos_answered_products answered = *seed;
    answered.call = *scene->call;
    changes_model_push(scene->out, POS_ANSWERED_PRODUCTS, &answered, sizeof answered);
}

static void add_change(const model_scene *scene, const pos_request_add *add, const model_plan *plan) {
    pos_change_set set = {.rev = 1, .price_cents = add->price_cents, .group = add->group, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL};
    pos_change_named named = {0};
    if (plan->evict != MODEL_NONE) changes_model_push(scene->out, POS_ITEM_DROPPED, &(pos_key){.key = scene->menu->items[plan->evict].key}, sizeof(pos_key));
    set.change = scene->menu->next_change == 0 ? 1u : scene->menu->next_change;
    set.key = plan->key;
    set.tax_group = plan->tax_group;
    set.unit = plan->unit;
    named.change = set.change;
    memcpy(named.name, add->name, sizeof named.name);
    changes_model_push(scene->out, POS_CHANGE_SET, &set, sizeof set);
    changes_model_push(scene->out, POS_CHANGE_NAMED, &named, sizeof named);
}

void changes_model_add(const model_scene *scene, const pos_request_add *add) {
    model_plan plan = {.evict = MODEL_NONE};
    pos_answered_products answered = {.group = add->group, .tax_group = add->tax_group, .unit = add->unit};
    add_plan(scene->menu, add, &plan);
    if (plan.problem != 0) {
        model_rejection(scene, &(pos_rejected){.reason = (uint8_t)plan.problem, .other = plan.other});
        answered.outcome = POS_OUTCOME_REFUSED;
        answered.reason = (uint8_t)plan.problem;
        answered.other = plan.other;
        answer_products(scene, &answered);
        return;
    }
    add_change(scene, add, &plan);
    answered.outcome = POS_OUTCOME_CHANGED;
    answered.key = plan.key;
    answer_products(scene, &answered);
}
