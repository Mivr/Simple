#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

typedef struct {
    pos_request_change_t request;
    uint32_t item;
    const pos_change_t *change;
} pos_edit_t;

static bool edit_bad(const pos_request_change_t *request) {
    unsigned mask = request->mask;
    if (mask == 0 || (mask & ~(unsigned)POS_FIELDS_ALL) != 0 || request->forbid > 1) return true;
    if (!pos_all_zero(request->reserved, sizeof request->reserved)) return true;
    if ((mask & POS_FIELD_NAME) == 0 && !pos_all_zero(request->name, sizeof request->name)) return true;
    if ((mask & POS_FIELD_PRICE) == 0 && request->price_cents != 0) return true;
    if ((mask & POS_FIELD_GROUP) == 0 && request->group != 0) return true;
    return (mask & POS_FIELD_SALES) == 0 && request->forbid != 0;
}

static bool not_on_pos(const pos_item_t *item) {
    return item->status == POS_STATUS_DELETED || (item->flags & POS_FLAG_GONE) != 0;
}

static bool discards(const pos_edit_t *edit) {
    const pos_change_t *change = edit->change;
    bool failed_add = change != NULL && change->kind == POS_CHANGE_ADD && change->state == POS_STATE_FAILED;
    return failed_add && edit->request.mask == POS_FIELD_SALES && edit->request.forbid == 1;
}

static bool same_as_view(const pos_slice_t *catalog, const pos_edit_t *edit) {
    const pos_request_change_t *request = &edit->request;
    pos_view_t view;
    pos_view_at(catalog, edit->item, &view);
    if ((request->mask & POS_FIELD_NAME) != 0 && !core_str_eq(view.name, pos_text(request->name, POS_NAME_BYTES))) {
        return false;
    }
    if ((request->mask & POS_FIELD_PRICE) != 0 && view.price_cents != request->price_cents) return false;
    if ((request->mask & POS_FIELD_GROUP) != 0 && (view.n_groups != 1 || view.groups[0] != request->group)) {
        return false;
    }
    return (request->mask & POS_FIELD_SALES) == 0 || (view.sale == POS_SALE_RETIRED) == (request->forbid == 1);
}

static void merge(const pos_slice_t *catalog, const pos_edit_t *edit, pos_change_t *merged) {
    const pos_request_change_t *request = &edit->request;
    if (edit->change != NULL) {
        *merged = *edit->change;
    } else {
        memset(merged, 0, sizeof *merged);
        merged->change = pos_first_change(catalog);
        merged->key = request->key;
        merged->kind = POS_CHANGE_UPDATE;
    }
    merged->rev++;
    merged->state = POS_STATE_WAITING;
    merged->mask = (uint8_t)(merged->mask | request->mask);
    if ((request->mask & POS_FIELD_NAME) != 0) memcpy(merged->name, request->name, sizeof merged->name);
    if ((request->mask & POS_FIELD_PRICE) != 0) merged->price_cents = request->price_cents;
    if ((request->mask & POS_FIELD_GROUP) != 0) merged->group = request->group;
    if ((request->mask & POS_FIELD_SALES) != 0) merged->forbid = request->forbid;
}

static bool checks_names(const pos_request_change_t *request) {
    if ((request->mask & (POS_FIELD_NAME | POS_FIELD_GROUP)) != 0) return true;
    return (request->mask & POS_FIELD_SALES) != 0 && request->forbid == 0;
}

static uint32_t edit_clash(const pos_slice_t *catalog, const pos_edit_t *edit) {
    pos_change_t merged;
    pos_view_t wanted;
    merge(catalog, edit, &merged);
    pos_view_of(&catalog->items[edit->item], &merged, &wanted);
    if (wanted.sale != POS_SALE_ON) return 0;
    return pos_clash(catalog, &wanted);
}

static uint8_t edit_problem(const pos_slice_t *catalog, const pos_edit_t *edit, uint32_t *other) {
    const pos_request_change_t *request = &edit->request;
    bool checked = edit->change == NULL || edit->change->state == POS_STATE_WAITING;
    if ((request->mask & POS_FIELD_NAME) != 0 && !pos_request_name_ok(request->name)) return POS_REJECT_BAD_NAME;
    if ((request->mask & POS_FIELD_PRICE) != 0 && !pos_price_ok(request->price_cents)) return POS_REJECT_BAD_PRICE;
    if ((request->mask & POS_FIELD_GROUP) != 0 && !pos_group_known(catalog, request->group)) {
        return POS_REJECT_UNKNOWN_GROUP;
    }
    if ((request->mask & POS_FIELD_GROUP) != 0 && pos_category_gone(catalog, request->group)) {
        return POS_REJECT_CATEGORY_GONE;
    }
    if (checked && same_as_view(catalog, edit)) return POS_REJECT_NO_CHANGE;
    if (checks_names(request)) *other = edit_clash(catalog, edit);
    if (*other != 0) return POS_REJECT_DUPLICATE_NAME;
    if (edit->change == NULL && !pos_change_room(catalog)) return POS_REJECT_CHANGES_FULL;
    return POS_ACCEPTED;
}

static uint8_t edit_gate(const pos_slice_t *catalog, const pos_edit_t *edit) {
    if (edit_bad(&edit->request)) return POS_REJECT_BAD_COMMAND;
    if (edit->item == POS_MISSING) return POS_REJECT_UNKNOWN_ITEM;
    if (not_on_pos(&catalog->items[edit->item])) return POS_REJECT_NOT_ON_POS;
    return POS_ACCEPTED;
}

static void emit_merge(const pos_reply_t *reply, const pos_edit_t *edit) {
    pos_change_t merged;
    pos_change_set_t set;
    pos_change_named_t named;
    merge(reply->catalog, edit, &merged);
    memset(&set, 0, sizeof set);
    set.change = merged.change;
    set.rev = merged.rev;
    set.key = merged.key;
    set.price_cents = merged.price_cents;
    set.group = merged.group;
    set.tax_group = merged.tax_group;
    set.unit = merged.unit;
    set.kind = merged.kind;
    set.mask = merged.mask;
    set.forbid = merged.forbid;
    pos_emit(reply, POS_CHANGE_SET, &set, sizeof set);
    if ((edit->request.mask & POS_FIELD_NAME) == 0) return;
    memset(&named, 0, sizeof named);
    named.change = merged.change;
    memcpy(named.name, merged.name, sizeof named.name);
    pos_emit(reply, POS_CHANGE_NAMED, &named, sizeof named);
}

static void read_edit(const pos_slice_t *catalog, pos_edit_t *edit) {
    uint32_t slot = pos_change_at_key(catalog, edit->request.key);
    edit->item = edit->request.key == 0 ? POS_MISSING : pos_item_at(catalog, edit->request.key);
    edit->change = slot == POS_MISSING ? NULL : &catalog->changes[slot];
}

void pos_react_request_change(const pos_reply_t *reply) {
    pos_edit_t edit;
    pos_rejected_t rejected;
    uint32_t other = 0;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_REQUEST_CHANGE), &edit.request, sizeof edit.request)) return;
    read_edit(reply->catalog, &edit);
    problem = edit_gate(reply->catalog, &edit);
    if (problem == POS_ACCEPTED && discards(&edit)) {
        pos_emit_dropped(reply, edit.request.key);
        return;
    }
    if (problem == POS_ACCEPTED) problem = edit_problem(reply->catalog, &edit, &other);
    if (problem != POS_ACCEPTED) {
        rejected = pos_refusal(reply, problem);
        rejected.key = edit.request.key;
        rejected.other = other;
        rejected.change = edit.change == NULL ? 0 : edit.change->change;
        pos_refuse(reply, &rejected);
        return;
    }
    emit_merge(reply, &edit);
}
