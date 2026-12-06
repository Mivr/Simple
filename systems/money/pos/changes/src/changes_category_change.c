#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

typedef struct changes_category_edit {
    pos_request_category_change request;
    uint32_t slot;
    const items_category_entry *entry;
} changes_category_edit;

static bool change_bad(const pos_request_category_change *request) {
    unsigned mask = request->mask;
    if (mask == 0 || (mask & ~(unsigned)POS_CATEGORY_FIELDS_ALL) != 0 || request->reserved != 0) return true;
    if ((mask & POS_CATEGORY_FIELD_NAME) == 0 && !changes_all_zero(request->name, sizeof request->name)) return true;
    return (mask & POS_CATEGORY_FIELD_ORDER) == 0 && request->order != 0;
}

static uint8_t change_gate(const changes_category_edit *edit) {
    const pos_request_category_change *request = &edit->request;
    if (change_bad(request)) return POS_REJECT_BAD_COMMAND;
    if (edit->slot == CHANGES_MISSING) return POS_REJECT_UNKNOWN_GROUP;
    if (changes_entry_is(edit->entry, POS_CATEGORY_FLAG_GONE)) return POS_REJECT_CATEGORY_GONE;
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0 && !changes_request_name_ok(request->name)) return POS_REJECT_BAD_NAME;
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) != 0 && request->order > POS_CATEGORY_ORDER_MAX) return POS_REJECT_BAD_ORDER;
    return CHANGES_ACCEPTED;
}

static unsigned merged_mask(const changes_category_edit *edit) {
    unsigned old = edit->entry->change != 0 ? edit->entry->mask : 0u;
    return old | edit->request.mask;
}

static uint8_t lock_problem(const items_menu *menu, const changes_category_edit *edit) {
    if (changes_entry_is(edit->entry, POS_CATEGORY_FLAG_LOCAL)) return CHANGES_ACCEPTED;
    if (changes_entry_is(edit->entry, POS_CATEGORY_FLAG_EXTRAS)) return POS_REJECT_CATEGORY_LOCKED;
    if ((menu->groups[edit->slot].flags & POS_FLAG_NAME_CUT) == 0) return CHANGES_ACCEPTED;
    return (merged_mask(edit) & POS_CATEGORY_FIELD_NAME) == 0 ? POS_REJECT_CATEGORY_NAME_CUT : CHANGES_ACCEPTED;
}

static bool same_as_view(const items_menu *menu, const changes_category_edit *edit) {
    const pos_request_category_change *request = &edit->request;
    core_str_t name = changes_category_name_at(menu, edit->slot);
    int32_t order;
    bool known;
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0 && !core_str_eq(name, changes_text(request->name, POS_NAME_BYTES))) return false;
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) == 0) return true;
    known = changes_category_order_at(menu, edit->slot, &order);
    return known && order == (int32_t)request->order;
}

static uint8_t clash_problem(const items_menu *menu, const changes_category_edit *edit, uint32_t *other) {
    uint32_t clash = CHANGES_MISSING;
    if ((edit->request.mask & POS_CATEGORY_FIELD_NAME) != 0) {
        clash = changes_category_clash(menu, changes_text(edit->request.name, POS_NAME_BYTES), edit->slot);
    }
    if (clash == CHANGES_MISSING) return CHANGES_ACCEPTED;
    *other = menu->groups[clash].group;
    return POS_REJECT_DUPLICATE_NAME;
}

static uint8_t change_problem(const items_menu *menu, const changes_category_edit *edit, uint32_t *other) {
    const items_category_entry *entry = edit->entry;
    uint8_t problem = lock_problem(menu, edit);
    if (problem != CHANGES_ACCEPTED) return problem;
    if ((entry->change == 0 || entry->state == POS_STATE_WAITING) && same_as_view(menu, edit)) return POS_REJECT_NO_CHANGE;
    if (entry->change != 0 && entry->rev == UINT32_MAX) return POS_REJECT_CHANGES_FULL;
    problem = clash_problem(menu, edit, other);
    if (problem != CHANGES_ACCEPTED) return problem;
    if (entry->change == 0 && menu->categories.next_change == UINT32_MAX) return POS_REJECT_CHANGES_FULL;
    return CHANGES_ACCEPTED;
}

static void emit_change(const changes_reply *reply, const changes_category_edit *edit) {
    const items_category_entry *entry = edit->entry;
    const pos_request_category_change *request = &edit->request;
    bool open = entry->change != 0;
    pos_category_change_set set = {.change = open ? entry->change : changes_first_category_change(reply->menu),
                                   .rev = open ? entry->rev + 1u : 1u, .group = reply->menu->groups[edit->slot].group,
                                   .order = open ? entry->want_order : 0,
                                   .kind = open ? entry->kind : (uint8_t)POS_CHANGE_UPDATE, .mask = (uint8_t)merged_mask(edit)};
    if (open) memcpy(set.name, entry->want_name, sizeof set.name);
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0) memcpy(set.name, request->name, sizeof set.name);
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) != 0) set.order = request->order;
    changes_put_category_change_set(reply, &set);
}

static void refuse_edit(const changes_reply *reply, const changes_category_edit *edit, uint8_t problem, changes_answer *answer) {
    pos_rejected rejected = changes_refusal(reply, problem);
    rejected.other = answer->other != 0 ? answer->other : edit->request.group;
    rejected.change = edit->entry == NULL ? 0 : edit->entry->change;
    changes_refused(reply, &rejected, answer);
}

static void edit_run(const changes_reply *reply, changes_category_edit *edit, changes_answer *answer) {
    uint8_t problem;
    edit->slot = edit->request.group == 0 ? CHANGES_MISSING : changes_group_at(reply->menu, edit->request.group);
    edit->entry = edit->slot == CHANGES_MISSING ? NULL : &reply->menu->categories.entries[edit->slot];
    problem = change_gate(edit);
    if (problem == CHANGES_ACCEPTED) problem = change_problem(reply->menu, edit, &answer->other);
    if (problem != CHANGES_ACCEPTED) {
        refuse_edit(reply, edit, problem, answer);
        return;
    }
    emit_change(reply, edit);
    answer->outcome = POS_OUTCOME_CHANGED;
}

void changes_request_category_change(const changes_reply *reply, const pos_request_category_change *request) {
    changes_category_edit edit = {.request = *request};
    changes_answer answer = {.group = request->group};
    edit_run(reply, &edit, &answer);
    changes_answer_categories(reply, &answer);
}
