#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

typedef struct {
    pos_request_category_change_t request;
    uint32_t slot;
    const pos_category_t *entry;
} pos_category_edit_t;

static uint32_t first_category_key(const pos_slice_t *catalog) {
    return catalog->categories.next_key == 0 ? 1u : catalog->categories.next_key;
}

static uint32_t first_category_change(const pos_slice_t *catalog) {
    return catalog->categories.next_change == 0 ? 1u : catalog->categories.next_change;
}

static bool add_bad(const pos_request_category_add_t *add) {
    unsigned mask = add->mask;
    if ((mask & POS_CATEGORY_FIELD_NAME) == 0 || (mask & ~(unsigned)POS_CATEGORY_FIELDS_ALL) != 0) return true;
    return add->reserved != 0 || ((mask & POS_CATEGORY_FIELD_ORDER) == 0 && add->order != 0);
}

static bool add_room(const pos_slice_t *catalog, uint32_t *evict) {
    if (first_category_key(catalog) > POS_CATEGORY_KEY_MAX) return false;
    if (catalog->categories.next_change == UINT32_MAX) return false;
    if (pos_group_at(catalog, 0) != POS_MISSING) return true;
    *evict = pos_evictable_group(catalog);
    return *evict != POS_MISSING;
}

static uint8_t add_problem(const pos_slice_t *catalog, const pos_request_category_add_t *add, uint32_t *other,
                           uint32_t *evict) {
    uint32_t clash;
    if (add_bad(add)) return POS_REJECT_BAD_COMMAND;
    if (!pos_request_name_ok(add->name)) return POS_REJECT_BAD_NAME;
    if (add->order > POS_CATEGORY_ORDER_MAX) return POS_REJECT_BAD_ORDER;
    clash = pos_category_clash(catalog, pos_text(add->name, POS_NAME_BYTES), POS_MISSING);
    if (clash != POS_MISSING) {
        *other = catalog->groups[clash].group;
        return POS_REJECT_DUPLICATE_NAME;
    }
    return add_room(catalog, evict) ? POS_ACCEPTED : POS_REJECT_GROUPS_FULL;
}

static void emit_add(const pos_reply_t *reply, const pos_request_category_add_t *add) {
    pos_category_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = first_category_change(reply->catalog);
    set.rev = 1;
    set.group = POS_GROUP_LOCAL + first_category_key(reply->catalog);
    set.order = add->order;
    set.kind = POS_CHANGE_ADD;
    set.mask = add->mask;
    memcpy(set.name, add->name, sizeof set.name);
    pos_emit(reply, POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

void pos_react_request_category_add(const pos_reply_t *reply) {
    pos_request_category_add_t add;
    pos_rejected_t rejected;
    uint32_t other = 0, evict = POS_MISSING;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_REQUEST_CATEGORY_ADD), &add, sizeof add)) return;
    problem = add_problem(reply->catalog, &add, &other, &evict);
    if (problem != POS_ACCEPTED) {
        rejected = pos_refusal(reply, problem);
        rejected.other = other;
        pos_refuse(reply, &rejected);
        return;
    }
    if (evict != POS_MISSING) pos_emit_group_dropped(reply, reply->catalog->groups[evict].group);
    emit_add(reply, &add);
}

static bool change_bad(const pos_request_category_change_t *request) {
    unsigned mask = request->mask;
    if (mask == 0 || (mask & ~(unsigned)POS_CATEGORY_FIELDS_ALL) != 0 || request->reserved != 0) return true;
    if ((mask & POS_CATEGORY_FIELD_NAME) == 0 && !pos_all_zero(request->name, sizeof request->name)) return true;
    return (mask & POS_CATEGORY_FIELD_ORDER) == 0 && request->order != 0;
}

static uint8_t change_gate(const pos_category_edit_t *edit) {
    const pos_request_category_change_t *request = &edit->request;
    if (change_bad(request)) return POS_REJECT_BAD_COMMAND;
    if (edit->slot == POS_MISSING) return POS_REJECT_UNKNOWN_GROUP;
    if (pos_entry_is(edit->entry, POS_CATEGORY_FLAG_GONE)) return POS_REJECT_CATEGORY_GONE;
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0 && !pos_request_name_ok(request->name)) {
        return POS_REJECT_BAD_NAME;
    }
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) != 0 && request->order > POS_CATEGORY_ORDER_MAX) {
        return POS_REJECT_BAD_ORDER;
    }
    return POS_ACCEPTED;
}

static unsigned merged_mask(const pos_category_edit_t *edit) {
    unsigned old = edit->entry->change != 0 ? edit->entry->mask : 0u;
    return old | edit->request.mask;
}

static uint8_t lock_problem(const pos_slice_t *catalog, const pos_category_edit_t *edit) {
    if (pos_entry_is(edit->entry, POS_CATEGORY_FLAG_LOCAL)) return POS_ACCEPTED;
    if (pos_entry_is(edit->entry, POS_CATEGORY_FLAG_EXTRAS)) return POS_REJECT_CATEGORY_LOCKED;
    if ((catalog->groups[edit->slot].flags & POS_FLAG_NAME_CUT) == 0) return POS_ACCEPTED;
    return (merged_mask(edit) & POS_CATEGORY_FIELD_NAME) == 0 ? POS_REJECT_CATEGORY_NAME_CUT : POS_ACCEPTED;
}

static bool same_as_view(const pos_slice_t *catalog, const pos_category_edit_t *edit) {
    const pos_request_category_change_t *request = &edit->request;
    core_str_t name = pos_category_name_at(catalog, edit->slot);
    bool known;
    int32_t order;
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0 && !core_str_eq(name, pos_text(request->name, POS_NAME_BYTES))) {
        return false;
    }
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) == 0) return true;
    order = pos_category_order_at(catalog, edit->slot, &known);
    return known && order == (int32_t)request->order;
}

static uint8_t change_problem(const pos_slice_t *catalog, const pos_category_edit_t *edit, uint32_t *other) {
    const pos_category_t *entry = edit->entry;
    uint8_t problem = lock_problem(catalog, edit);
    uint32_t clash = POS_MISSING;
    if (problem != POS_ACCEPTED) return problem;
    if ((entry->change == 0 || entry->state == POS_STATE_WAITING) && same_as_view(catalog, edit)) {
        return POS_REJECT_NO_CHANGE;
    }
    if ((edit->request.mask & POS_CATEGORY_FIELD_NAME) != 0) {
        clash = pos_category_clash(catalog, pos_text(edit->request.name, POS_NAME_BYTES), edit->slot);
    }
    if (clash != POS_MISSING) {
        *other = catalog->groups[clash].group;
        return POS_REJECT_DUPLICATE_NAME;
    }
    if (entry->change == 0 && catalog->categories.next_change == UINT32_MAX) return POS_REJECT_CHANGES_FULL;
    return POS_ACCEPTED;
}

static void emit_change(const pos_reply_t *reply, const pos_category_edit_t *edit) {
    const pos_category_t *entry = edit->entry;
    const pos_request_category_change_t *request = &edit->request;
    pos_category_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = entry->change != 0 ? entry->change : first_category_change(reply->catalog);
    set.rev = entry->change != 0 ? entry->rev + 1u : 1u;
    set.kind = entry->change != 0 ? entry->kind : (uint8_t)POS_CHANGE_UPDATE;
    set.group = reply->catalog->groups[edit->slot].group;
    set.mask = (uint8_t)merged_mask(edit);
    set.order = entry->change != 0 ? entry->want_order : 0;
    if (entry->change != 0) memcpy(set.name, entry->want_name, sizeof set.name);
    if ((request->mask & POS_CATEGORY_FIELD_NAME) != 0) memcpy(set.name, request->name, sizeof set.name);
    if ((request->mask & POS_CATEGORY_FIELD_ORDER) != 0) set.order = request->order;
    pos_emit(reply, POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

void pos_react_request_category_change(const pos_reply_t *reply) {
    pos_category_edit_t edit;
    pos_rejected_t rejected;
    uint32_t other = 0;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_REQUEST_CATEGORY_CHANGE), &edit.request, sizeof edit.request)) return;
    edit.slot = edit.request.group == 0 ? POS_MISSING : pos_group_at(reply->catalog, edit.request.group);
    edit.entry = edit.slot == POS_MISSING ? NULL : pos_entry(reply->catalog, edit.slot);
    problem = change_gate(&edit);
    if (problem == POS_ACCEPTED) problem = change_problem(reply->catalog, &edit, &other);
    if (problem != POS_ACCEPTED) {
        rejected = pos_refusal(reply, problem);
        rejected.other = other != 0 ? other : edit.request.group;
        rejected.change = edit.entry == NULL ? 0 : edit.entry->change;
        pos_refuse(reply, &rejected);
        return;
    }
    emit_change(reply, &edit);
}

static uint8_t discard_problem(const pos_slice_t *catalog, const pos_group_id_t *discard, uint32_t slot,
                               uint32_t *key) {
    const pos_category_t *entry;
    if (discard->group == 0 || discard->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (slot == POS_MISSING) return POS_REJECT_UNKNOWN_GROUP;
    entry = pos_entry(catalog, slot);
    if (!pos_entry_is(entry, POS_CATEGORY_FLAG_LOCAL) || entry->change == 0) return POS_REJECT_NOT_DISCARDABLE;
    if (entry->kind != POS_CHANGE_ADD || entry->state != POS_STATE_FAILED) return POS_REJECT_NOT_DISCARDABLE;
    *key = pos_item_key_naming(catalog, discard->group);
    return *key != 0 ? POS_REJECT_CATEGORY_IN_USE : POS_ACCEPTED;
}

void pos_react_request_category_discard(const pos_reply_t *reply) {
    pos_group_id_t discard, dropped;
    pos_rejected_t rejected;
    uint32_t slot, key = 0;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_REQUEST_CATEGORY_DISCARD), &discard, sizeof discard)) return;
    slot = discard.group == 0 ? POS_MISSING : pos_group_at(reply->catalog, discard.group);
    problem = discard_problem(reply->catalog, &discard, slot, &key);
    if (problem != POS_ACCEPTED) {
        rejected = pos_refusal(reply, problem);
        rejected.other = discard.group;
        rejected.key = key;
        rejected.change = slot == POS_MISSING ? 0 : pos_entry(reply->catalog, slot)->change;
        pos_refuse(reply, &rejected);
        return;
    }
    memset(&dropped, 0, sizeof dropped);
    dropped.group = discard.group;
    pos_emit(reply, POS_CATEGORY_DROPPED, &dropped, sizeof dropped);
}
