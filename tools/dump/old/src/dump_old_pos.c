#include "systems/club/pos/catalog/catalog.h"
#include "tools/dump/old/src/dump_old_walk.h"

static const char *const group_keys[POS_ITEM_GROUPS] = {"group_1", "group_2", "group_3", "group_4"};

static bool item_used(const void *item) {
    return ((const pos_item_t *)item)->key != 0;
}

static int item_order(const void *left, const void *right) {
    return dump_old_order_unsigned(((const pos_item_t *)left)->key, ((const pos_item_t *)right)->key);
}

static bool group_used(const void *item) {
    return ((const pos_group_t *)item)->group != 0;
}

static int group_order(const void *left, const void *right) {
    return dump_old_order_unsigned(((const pos_group_t *)left)->group, ((const pos_group_t *)right)->group);
}

static bool change_used(const void *item) {
    return ((const pos_change_t *)item)->change != 0;
}

static int change_order(const void *left, const void *right) {
    return dump_old_order_unsigned(((const pos_change_t *)left)->change, ((const pos_change_t *)right)->change);
}

static void item_fields(dump_old_writer *writer, const pos_item_t *item) {
    dump_old_unsigned(writer, "pos_id", item->pos_id);
    dump_old_signed(writer, "price", item->price_cents);
    dump_old_unsigned(writer, "tax_group", item->tax_group);
    dump_old_unsigned(writer, "unit", item->unit);
    for (size_t index = 0; index < POS_ITEM_GROUPS; index++) dump_old_unsigned(writer, group_keys[index], item->groups[index]);
    dump_old_unsigned(writer, "n_groups", item->n_groups);
    dump_old_unsigned(writer, "status", item->status);
    dump_old_unsigned(writer, "forbid", item->forbid);
    dump_old_unsigned(writer, "flags", item->flags);
    dump_old_unsigned(writer, "last", item->last);
}

static void print_item(dump_old_writer *writer, const pos_item_t *item) {
    dump_old_begin(writer, "pos.item");
    dump_old_unsigned(writer, "key", item->key);
    item_fields(writer, item);
    dump_old_text(writer, "inv", item->inv, sizeof item->inv);
    dump_old_text(writer, "name", item->name, sizeof item->name);
    dump_old_end(writer);
}

static void print_change(dump_old_writer *writer, const pos_change_t *change) {
    dump_old_begin(writer, "pos.change");
    dump_old_unsigned(writer, "change", change->change);
    dump_old_unsigned(writer, "rev", change->rev);
    dump_old_unsigned(writer, "key", change->key);
    dump_old_signed(writer, "price", change->price_cents);
    dump_old_unsigned(writer, "group", change->group);
    dump_old_unsigned(writer, "tax_group", change->tax_group);
    dump_old_unsigned(writer, "unit", change->unit);
    dump_old_unsigned(writer, "kind", change->kind);
    dump_old_unsigned(writer, "state", change->state);
    dump_old_unsigned(writer, "mask", change->mask);
    dump_old_unsigned(writer, "forbid", change->forbid);
    dump_old_text(writer, "name", change->name, sizeof change->name);
    dump_old_text(writer, "reason", change->reason, sizeof change->reason);
    dump_old_end(writer);
}

static void print_category(dump_old_writer *writer, const pos_category_t *entry, uint32_t group) {
    dump_old_begin(writer, "pos.category");
    dump_old_unsigned(writer, "group", group);
    dump_old_unsigned(writer, "key", entry->key);
    dump_old_signed(writer, "order", entry->order);
    dump_old_unsigned(writer, "stand", entry->stand);
    dump_old_unsigned(writer, "change", entry->change);
    dump_old_unsigned(writer, "rev", entry->rev);
    dump_old_unsigned(writer, "want_order", entry->want_order);
    dump_old_unsigned(writer, "flags", entry->flags);
    dump_old_unsigned(writer, "kind", entry->kind);
    dump_old_unsigned(writer, "state", entry->state);
    dump_old_unsigned(writer, "mask", entry->mask);
    dump_old_text(writer, "stand_name", entry->stand_name, sizeof entry->stand_name);
    dump_old_text(writer, "want_name", entry->want_name, sizeof entry->want_name);
    dump_old_text(writer, "reason", entry->reason, sizeof entry->reason);
    dump_old_end(writer);
}

static void print_group(dump_old_writer *writer, const pos_slice_t *slice, const pos_group_t *group) {
    const pos_category_t *entry = &slice->categories.entries[group - slice->groups];
    dump_old_begin(writer, "pos.group");
    dump_old_unsigned(writer, "group", group->group);
    dump_old_unsigned(writer, "flags", group->flags);
    dump_old_text(writer, "name", group->name, sizeof group->name);
    dump_old_end(writer);
    print_category(writer, entry, group->group);
}

static void print_items(dump_old_writer *writer, const pos_slice_t *slice) {
    dump_old_walk walk = {slice->items, sizeof slice->items[0], POS_ITEMS_CAP, item_used, item_order};
    const void *item = dump_old_walk_next(&walk, NULL);
    while (item != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_item(writer, item);
        item = dump_old_walk_next(&walk, item);
    }
}

static void print_groups(dump_old_writer *writer, const pos_slice_t *slice) {
    dump_old_walk walk = {slice->groups, sizeof slice->groups[0], POS_GROUPS_CAP, group_used, group_order};
    const void *group = dump_old_walk_next(&walk, NULL);
    while (group != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_group(writer, slice, group);
        group = dump_old_walk_next(&walk, group);
    }
}

static void print_changes(dump_old_writer *writer, const pos_slice_t *slice) {
    dump_old_walk walk = {slice->changes, sizeof slice->changes[0], POS_CHANGES_CAP, change_used, change_order};
    const void *change = dump_old_walk_next(&walk, NULL);
    while (change != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_change(writer, change);
        change = dump_old_walk_next(&walk, change);
    }
}

static void print_counts(dump_old_writer *writer, const pos_slice_t *slice) {
    dump_old_begin(writer, "pos.counts");
    dump_old_unsigned(writer, "items", slice->n_items);
    dump_old_unsigned(writer, "groups", slice->n_groups);
    dump_old_unsigned(writer, "changes", slice->n_changes);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "unapplied", slice->n_unapplied);
    dump_old_unsigned(writer, "next_key", slice->next_key);
    dump_old_unsigned(writer, "next_change", slice->next_change);
    dump_old_unsigned(writer, "category_next_key", slice->categories.next_key);
    dump_old_unsigned(writer, "category_next_change", slice->categories.next_change);
    dump_old_unsigned(writer, "category_changes", slice->categories.n_changes);
    dump_old_end(writer);
}

void dump_old_pos(dump_old_writer *writer) {
    const pos_slice_t *slice = dump_old_slice(writer, CLUB_SLICE_POS, sizeof(pos_slice_t));
    if (slice == NULL) return;
    print_items(writer, slice);
    print_groups(writer, slice);
    print_changes(writer, slice);
    print_counts(writer, slice);
}
