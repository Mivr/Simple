#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

typedef struct changes_category_plan {
    uint32_t evict;
    uint32_t other;
    uint8_t problem;
} changes_category_plan;

static bool add_bad(const pos_request_category_add *add) {
    unsigned mask = add->mask;
    if ((mask & POS_CATEGORY_FIELD_NAME) == 0 || (mask & ~(unsigned)POS_CATEGORY_FIELDS_ALL) != 0) return true;
    if (!changes_all_zero(add->reserved, sizeof add->reserved)) return true;
    return (mask & POS_CATEGORY_FIELD_ORDER) == 0 && add->order != 0;
}

static bool add_room(const items_menu *menu, uint32_t *evict) {
    *evict = CHANGES_MISSING;
    if (changes_first_category_key(menu) > CHANGES_CATEGORY_KEY_MAX) return false;
    if (menu->categories.next_change == UINT32_MAX) return false;
    if (changes_group_at(menu, 0) != CHANGES_MISSING) return true;
    *evict = changes_evictable_group(menu);
    return *evict != CHANGES_MISSING;
}

static changes_category_plan add_plan(const items_menu *menu, const pos_request_category_add *add) {
    changes_category_plan plan = {.evict = CHANGES_MISSING, .other = 0, .problem = CHANGES_ACCEPTED};
    uint32_t clash;
    if (add_bad(add)) plan.problem = POS_REJECT_BAD_COMMAND;
    else if (!changes_request_name_ok(add->name)) plan.problem = POS_REJECT_BAD_NAME;
    else if (add->order > POS_CATEGORY_ORDER_MAX) plan.problem = POS_REJECT_BAD_ORDER;
    if (plan.problem != CHANGES_ACCEPTED) return plan;
    clash = changes_category_clash(menu, changes_text(add->name, POS_NAME_BYTES), CHANGES_MISSING);
    if (clash != CHANGES_MISSING) {
        plan.other = menu->groups[clash].group;
        plan.problem = POS_REJECT_DUPLICATE_NAME;
    } else if (!add_room(menu, &plan.evict)) {
        plan.problem = POS_REJECT_GROUPS_FULL;
    }
    return plan;
}

static uint32_t emit_add(const changes_reply *reply, const pos_request_category_add *add) {
    pos_category_change_set set = {.change = changes_first_category_change(reply->menu), .rev = 1,
                                   .group = POS_GROUP_LOCAL + changes_first_category_key(reply->menu),
                                   .order = (uint16_t)add->order, .kind = POS_CHANGE_ADD, .mask = add->mask};
    memcpy(set.name, add->name, sizeof set.name);
    changes_put_category_change_set(reply, &set);
    return set.group;
}

static void add_run(const changes_reply *reply, const pos_request_category_add *add, changes_answer *answer) {
    changes_category_plan plan = add_plan(reply->menu, add);
    pos_rejected rejected = changes_refusal(reply, plan.problem);
    if (plan.problem != CHANGES_ACCEPTED) {
        rejected.other = plan.other;
        changes_refused(reply, &rejected, answer);
        return;
    }
    if (plan.evict != CHANGES_MISSING) changes_put_group_dropped(reply, reply->menu->groups[plan.evict].group);
    answer->group = emit_add(reply, add);
    answer->outcome = POS_OUTCOME_CHANGED;
}

void changes_request_category_add(const changes_reply *reply, const pos_request_category_add *add) {
    changes_answer answer = {.group = 0};
    add_run(reply, add, &answer);
    changes_answer_categories(reply, &answer);
}
