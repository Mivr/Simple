#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

typedef struct changes_add_plan {
    uint32_t key;
    uint32_t evict;
    uint32_t other;
    uint8_t problem;
} changes_add_plan;

static uint8_t fill_defaults(const items_menu *menu, pos_request_add *add) {
    if (add->tax_group != 0 && add->unit != 0) return CHANGES_ACCEPTED;
    uint32_t source = changes_default_source(menu, add->group);
    if (source == CHANGES_MISSING) return POS_REJECT_NO_DEFAULTS;
    if (add->tax_group == 0) add->tax_group = menu->items[source].tax_group;
    if (add->unit == 0) add->unit = menu->items[source].unit;
    return CHANGES_ACCEPTED;
}

static uint8_t add_problem(const items_menu *menu, pos_request_add *add) {
    if (!changes_request_name_ok(add->name)) return POS_REJECT_BAD_NAME;
    if (!changes_price_ok(add->price_cents)) return POS_REJECT_BAD_PRICE;
    if (!changes_group_known(menu, add->group)) return POS_REJECT_UNKNOWN_GROUP;
    if (changes_category_gone(menu, add->group)) return POS_REJECT_CATEGORY_GONE;
    if (add->tax_group != 0 && !changes_tax_group_in_use(menu, add->tax_group)) return POS_REJECT_UNKNOWN_TAX_GROUP;
    if (add->unit != 0 && !changes_unit_in_use(menu, add->unit)) return POS_REJECT_UNKNOWN_UNIT;
    return fill_defaults(menu, add);
}

static uint32_t add_clash(const items_menu *menu, const pos_request_add *add) {
    changes_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.name = changes_text(add->name, POS_NAME_BYTES);
    wanted.groups[0] = add->group;
    wanted.n_groups = 1;
    wanted.sale = ITEMS_SALE_ON;
    return changes_clash(menu, &wanted);
}

static void add_room(const items_menu *menu, changes_add_plan *plan) {
    plan->key = changes_free_key(menu);
    if (plan->key == 0 || !changes_item_room(menu, &plan->evict)) {
        plan->problem = POS_REJECT_ITEMS_FULL;
    } else if (!changes_change_room(menu)) {
        plan->problem = POS_REJECT_CHANGES_FULL;
    }
}

static changes_add_plan add_plan(const items_menu *menu, pos_request_add *add) {
    changes_add_plan plan = {.key = 0, .evict = CHANGES_MISSING, .other = 0, .problem = add_problem(menu, add)};
    if (plan.problem == CHANGES_ACCEPTED) plan.other = add_clash(menu, add);
    if (plan.other != 0) plan.problem = POS_REJECT_DUPLICATE_NAME;
    if (plan.problem == CHANGES_ACCEPTED) add_room(menu, &plan);
    return plan;
}

static void emit_add(const changes_reply *reply, const pos_request_add *add, uint32_t key) {
    pos_change_set set = {.change = changes_first_change(reply->menu), .rev = 1, .key = key, .price_cents = add->price_cents,
                          .group = add->group, .tax_group = add->tax_group, .unit = add->unit, .kind = POS_CHANGE_ADD,
                          .mask = POS_FIELDS_ALL};
    pos_change_named named = {.change = set.change};
    memcpy(named.name, add->name, sizeof named.name);
    changes_put_change_set(reply, &set);
    changes_put_change_named(reply, &named);
}

static void add_run(const changes_reply *reply, pos_request_add *add, changes_answer *answer) {
    changes_add_plan plan = add_plan(reply->menu, add);
    pos_rejected rejected = changes_refusal(reply, plan.problem);
    if (plan.problem != CHANGES_ACCEPTED) {
        rejected.other = plan.other;
        changes_refused(reply, &rejected, answer);
        return;
    }
    if (plan.evict != CHANGES_MISSING) changes_put_item_dropped(reply, reply->menu->items[plan.evict].key);
    emit_add(reply, add, plan.key);
    answer->outcome = POS_OUTCOME_CHANGED;
    answer->key = plan.key;
}

void changes_request_add(const changes_reply *reply, const pos_request_add *add) {
    pos_request_add work = *add;
    changes_answer answer = {.group = add->group, .tax_group = add->tax_group, .unit = add->unit};
    add_run(reply, &work, &answer);
    changes_answer_products(reply, &answer);
}
