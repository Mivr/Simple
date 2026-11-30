#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static uint8_t fill_defaults(const pos_slice_t *catalog, pos_request_add_t *add) {
    uint32_t source;
    if (add->tax_group != 0 && add->unit != 0) return POS_ACCEPTED;
    source = pos_default_source(catalog, add->group);
    if (source == POS_MISSING) return POS_REJECT_NO_DEFAULTS;
    if (add->tax_group == 0) add->tax_group = catalog->items[source].tax_group;
    if (add->unit == 0) add->unit = catalog->items[source].unit;
    return POS_ACCEPTED;
}

static uint8_t add_problem(const pos_slice_t *catalog, pos_request_add_t *add) {
    if (!pos_request_name_ok(add->name)) return POS_REJECT_BAD_NAME;
    if (!pos_price_ok(add->price_cents)) return POS_REJECT_BAD_PRICE;
    if (!pos_group_known(catalog, add->group)) return POS_REJECT_UNKNOWN_GROUP;
    if (pos_category_gone(catalog, add->group)) return POS_REJECT_CATEGORY_GONE;
    if (add->tax_group != 0 && !pos_tax_group_in_use(catalog, add->tax_group)) return POS_REJECT_UNKNOWN_TAX_GROUP;
    if (add->unit != 0 && !pos_unit_in_use(catalog, add->unit)) return POS_REJECT_UNKNOWN_UNIT;
    return fill_defaults(catalog, add);
}

static uint32_t add_clash(const pos_slice_t *catalog, const pos_request_add_t *add) {
    pos_view_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.name = pos_text(add->name, POS_NAME_BYTES);
    wanted.groups[0] = add->group;
    wanted.n_groups = 1;
    return pos_clash(catalog, &wanted);
}

static bool inv_taken(const pos_slice_t *catalog, const char *inv) {
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const pos_item_t *item = &catalog->items[slot];
        if (item->key != 0 && (item->flags & POS_FLAG_INV_CUT) == 0 && pos_inv_equal(item->inv, inv)) return true;
    }
    return false;
}

static uint32_t add_key(const pos_slice_t *catalog) {
    uint32_t key = pos_first_key(catalog), tries;
    char inv[POS_INV_BYTES];
    for (tries = 0; tries <= POS_ITEMS_CAP && key < UINT32_MAX; tries++, key++) {
        pos_club_inv(key, inv);
        if (!inv_taken(catalog, inv)) return key;
    }
    return 0;
}

static void emit_add(const pos_reply_t *reply, const pos_request_add_t *add, uint32_t key) {
    pos_change_set_t set;
    pos_change_named_t named;
    memset(&set, 0, sizeof set);
    set.change = pos_first_change(reply->catalog);
    set.rev = 1;
    set.key = key;
    set.price_cents = add->price_cents;
    set.group = add->group;
    set.tax_group = add->tax_group;
    set.unit = add->unit;
    set.kind = POS_CHANGE_ADD;
    set.mask = POS_FIELDS_ALL;
    pos_emit(reply, POS_CHANGE_SET, &set, sizeof set);
    memset(&named, 0, sizeof named);
    named.change = set.change;
    memcpy(named.name, add->name, sizeof named.name);
    pos_emit(reply, POS_CHANGE_NAMED, &named, sizeof named);
}

void pos_react_request_add(const pos_reply_t *reply) {
    pos_request_add_t add;
    pos_rejected_t rejected;
    uint32_t key = 0, evict = POS_MISSING, other = 0;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_REQUEST_ADD), &add, sizeof add)) return;
    problem = add_problem(reply->catalog, &add);
    if (problem == POS_ACCEPTED) other = add_clash(reply->catalog, &add);
    if (other != 0) problem = POS_REJECT_DUPLICATE_NAME;
    if (problem == POS_ACCEPTED) key = add_key(reply->catalog);
    if (problem == POS_ACCEPTED && (key == 0 || !pos_item_room(reply->catalog, &evict))) {
        problem = POS_REJECT_ITEMS_FULL;
    }
    if (problem == POS_ACCEPTED && !pos_change_room(reply->catalog)) problem = POS_REJECT_CHANGES_FULL;
    if (problem != POS_ACCEPTED) {
        rejected = pos_refusal(reply, problem);
        rejected.other = other;
        pos_refuse(reply, &rejected);
        return;
    }
    if (evict != POS_MISSING) pos_emit_dropped(reply, reply->catalog->items[evict].key);
    emit_add(reply, &add, key);
}
