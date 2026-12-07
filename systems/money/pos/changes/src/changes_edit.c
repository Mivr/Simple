#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

typedef struct changes_edit {
    pos_request_change request;
    uint32_t item;
    const items_change *change;
} changes_edit;

static bool stray_fields(const pos_request_change *request) {
    unsigned mask = request->mask;
    if ((mask & POS_FIELD_NAME) == 0 && !changes_all_zero(request->name, sizeof request->name)) return true;
    if ((mask & POS_FIELD_PRICE) == 0 && request->price_cents != 0) return true;
    if ((mask & POS_FIELD_GROUP) == 0 && request->group != 0) return true;
    return (mask & POS_FIELD_SALES) == 0 && request->forbid != 0;
}

static bool edit_bad(const pos_request_change *request) {
    unsigned mask = request->mask;
    if (mask == 0 || (mask & ~(unsigned)POS_FIELDS_ALL) != 0 || request->forbid > 1) return true;
    if (!changes_all_zero(request->reserved, sizeof request->reserved)) return true;
    return stray_fields(request);
}

static bool not_on_pos(const items_item *item) {
    return item->status == POS_STATUS_DELETED || (item->flags & POS_FLAG_GONE) != 0;
}

static bool discards(const changes_edit *edit) {
    const items_change *change = edit->change;
    bool failed_add = change != NULL && change->kind == POS_CHANGE_ADD && change->state == POS_STATE_FAILED;
    return failed_add && edit->request.mask == POS_FIELD_SALES && edit->request.forbid == 1;
}

static bool same_group(const items_view *shown, const pos_request_change *request) {
    return shown->n_groups == 1 && shown->groups[0] == request->group;
}

static bool same_as_view(const items_menu *menu, const changes_edit *edit) {
    const pos_request_change *request = &edit->request;
    items_view shown;
    if (!items_item_view(menu, request->key, &shown)) return false;
    if ((request->mask & POS_FIELD_NAME) != 0 && !core_str_eq(shown.name, changes_text(request->name, POS_NAME_BYTES))) return false;
    if ((request->mask & POS_FIELD_PRICE) != 0 && shown.price_cents != request->price_cents) return false;
    if ((request->mask & POS_FIELD_GROUP) != 0 && !same_group(&shown, request)) return false;
    return (request->mask & POS_FIELD_SALES) == 0 || (shown.sale == ITEMS_SALE_RETIRED) == (request->forbid == 1);
}

static void merge(const items_menu *menu, const changes_edit *edit, items_change *merged) {
    const pos_request_change *request = &edit->request;
    if (edit->change != NULL) {
        *merged = *edit->change;
    } else {
        memset(merged, 0, sizeof *merged);
        merged->change = changes_first_change(menu);
        merged->key = request->key;
        merged->kind = POS_CHANGE_UPDATE;
    }
    merged->rev = merged->rev == UINT32_MAX ? merged->rev : merged->rev + 1u;
    merged->state = POS_STATE_WAITING;
    merged->mask = (uint8_t)(merged->mask | request->mask);
    if ((request->mask & POS_FIELD_NAME) != 0) memcpy(merged->name, request->name, sizeof merged->name);
    if ((request->mask & POS_FIELD_PRICE) != 0) merged->price_cents = request->price_cents;
    if ((request->mask & POS_FIELD_GROUP) != 0) merged->group = request->group;
    if ((request->mask & POS_FIELD_SALES) != 0) merged->forbid = request->forbid;
}

static bool checks_names(const pos_request_change *request) {
    if ((request->mask & (POS_FIELD_NAME | POS_FIELD_GROUP)) != 0) return true;
    return (request->mask & POS_FIELD_SALES) != 0 && request->forbid == 0;
}

static changes_wanted wanted_of(const items_item *item, const items_change *merged) {
    changes_wanted wanted = {.key = item->key, .n_groups = item->n_groups <= POS_ITEM_GROUPS ? item->n_groups : POS_ITEM_GROUPS};
    uint8_t forbid = (merged->mask & POS_FIELD_SALES) != 0 ? merged->forbid : item->forbid;
    memcpy(wanted.groups, item->groups, sizeof wanted.groups);
    wanted.name = changes_text(item->name, POS_NAME_BYTES);
    if ((merged->mask & POS_FIELD_NAME) != 0) wanted.name = changes_text(merged->name, POS_NAME_BYTES);
    if ((merged->mask & POS_FIELD_GROUP) != 0) {
        memset(wanted.groups, 0, sizeof wanted.groups);
        wanted.groups[0] = merged->group;
        wanted.n_groups = 1;
    }
    wanted.sale = forbid != 0 ? ITEMS_SALE_RETIRED : ITEMS_SALE_ON;
    return wanted;
}

static uint32_t edit_clash(const items_menu *menu, const changes_edit *edit) {
    items_change merged;
    changes_wanted wanted;
    merge(menu, edit, &merged);
    wanted = wanted_of(&menu->items[edit->item], &merged);
    if (wanted.sale != ITEMS_SALE_ON) return 0;
    return changes_clash(menu, &wanted);
}

static uint8_t value_problem(const items_menu *menu, const pos_request_change *request) {
    if ((request->mask & POS_FIELD_NAME) != 0 && !changes_request_name_ok(request->name)) return POS_REJECT_BAD_NAME;
    if ((request->mask & POS_FIELD_PRICE) != 0 && !changes_price_ok(request->price_cents)) return POS_REJECT_BAD_PRICE;
    if ((request->mask & POS_FIELD_GROUP) == 0) return CHANGES_ACCEPTED;
    if (!changes_group_known(menu, request->group)) return POS_REJECT_UNKNOWN_GROUP;
    return changes_category_gone(menu, request->group) ? POS_REJECT_CATEGORY_GONE : CHANGES_ACCEPTED;
}

static uint8_t clash_problem(const items_menu *menu, const changes_edit *edit, uint32_t *other) {
    if (checks_names(&edit->request)) *other = edit_clash(menu, edit);
    if (*other != 0) return POS_REJECT_DUPLICATE_NAME;
    if (edit->change == NULL && !changes_change_room(menu)) return POS_REJECT_CHANGES_FULL;
    return CHANGES_ACCEPTED;
}

static uint8_t edit_problem(const items_menu *menu, const changes_edit *edit, uint32_t *other) {
    bool checked = edit->change == NULL || edit->change->state == POS_STATE_WAITING;
    uint8_t problem = value_problem(menu, &edit->request);
    if (problem != CHANGES_ACCEPTED) return problem;
    if (checked && same_as_view(menu, edit)) return POS_REJECT_NO_CHANGE;
    if (edit->change != NULL && edit->change->rev == UINT32_MAX) return POS_REJECT_CHANGES_FULL;
    return clash_problem(menu, edit, other);
}

static uint8_t edit_gate(const items_menu *menu, const changes_edit *edit) {
    if (edit_bad(&edit->request)) return POS_REJECT_BAD_COMMAND;
    if (edit->item == CHANGES_MISSING) return POS_REJECT_UNKNOWN_ITEM;
    if (not_on_pos(&menu->items[edit->item])) return POS_REJECT_NOT_ON_POS;
    return CHANGES_ACCEPTED;
}

static void emit_merge(const changes_reply *reply, const changes_edit *edit, changes_answer *answer) {
    items_change merged;
    pos_change_named named = {.change = 0};
    merge(reply->menu, edit, &merged);
    pos_change_set set = (pos_change_set){.change = merged.change, .rev = merged.rev, .key = merged.key, .price_cents = merged.price_cents,
                           .group = merged.group, .tax_group = merged.tax_group, .unit = merged.unit, .kind = merged.kind,
                           .mask = merged.mask, .forbid = merged.forbid};
    changes_put_change_set(reply, &set);
    answer->outcome = POS_OUTCOME_CHANGED;
    answer->key = merged.key;
    if ((edit->request.mask & POS_FIELD_NAME) == 0) return;
    named.change = merged.change;
    memcpy(named.name, merged.name, sizeof named.name);
    changes_put_change_named(reply, &named);
}

static void refuse_edit(const changes_reply *reply, const changes_edit *edit, changes_answer *answer) {
    pos_rejected rejected = changes_refusal(reply, answer->reason);
    rejected.key = edit->request.key;
    rejected.other = answer->other;
    rejected.change = edit->change == NULL ? 0 : edit->change->change;
    changes_refused(reply, &rejected, answer);
}

static void edit_run(const changes_reply *reply, changes_edit *edit, changes_answer *answer) {
    uint32_t slot = changes_change_at_key(reply->menu, edit->request.key);
    uint8_t problem;
    edit->item = edit->request.key == 0 ? CHANGES_MISSING : changes_item_at(reply->menu, edit->request.key);
    edit->change = slot == CHANGES_MISSING ? NULL : &reply->menu->changes[slot];
    problem = edit_gate(reply->menu, edit);
    if (problem == CHANGES_ACCEPTED && discards(edit)) {
        changes_put_item_dropped(reply, edit->request.key);
        answer->outcome = POS_OUTCOME_DROPPED;
        return;
    }
    if (problem == CHANGES_ACCEPTED) problem = edit_problem(reply->menu, edit, &answer->other);
    if (problem == CHANGES_ACCEPTED) {
        emit_merge(reply, edit, answer);
        return;
    }
    answer->reason = problem;
    refuse_edit(reply, edit, answer);
}

void changes_request_change(const changes_reply *reply, const pos_request_change *request) {
    changes_edit edit = {.request = *request};
    changes_answer answer = {.key = request->key, .group = request->group};
    edit_run(reply, &edit, &answer);
    changes_answer_products(reply, &answer);
}
