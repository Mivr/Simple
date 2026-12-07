#include "systems/money/pos/items/items.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static const char *const group_keys[POS_ITEM_GROUPS] = {"group_1", "group_2", "group_3", "group_4"};

static bool item_used(const void *item) {
    return ((const items_item *)item)->key != 0;
}

static int item_order(const void *left, const void *right) {
    return dump_money_order_unsigned(((const items_item *)left)->key, ((const items_item *)right)->key);
}

static bool group_used(const void *item) {
    return ((const pos_group *)item)->group != 0;
}

static int group_order(const void *left, const void *right) {
    return dump_money_order_unsigned(((const pos_group *)left)->group, ((const pos_group *)right)->group);
}

static bool change_used(const void *item) {
    return ((const items_change *)item)->change != 0;
}

static int change_order(const void *left, const void *right) {
    return dump_money_order_unsigned(((const items_change *)left)->change, ((const items_change *)right)->change);
}

static void item_fields(dump_new_writer *writer, const items_item *item) {
    dump_new_unsigned(writer, "pos_id", item->pos_id);
    dump_new_signed(writer, "price", item->price_cents);
    dump_new_unsigned(writer, "tax_group", item->tax_group);
    dump_new_unsigned(writer, "unit", item->unit);
    for (size_t index = 0; index < POS_ITEM_GROUPS; index++) dump_new_unsigned(writer, group_keys[index], item->groups[index]);
    dump_new_unsigned(writer, "n_groups", item->n_groups);
    dump_new_unsigned(writer, "status", item->status);
    dump_new_unsigned(writer, "forbid", item->forbid);
    dump_new_unsigned(writer, "flags", item->flags);
    dump_new_unsigned(writer, "last", item->last);
}

typedef void (*pos_printer)(dump_new_writer *writer, const items_menu *menu, const void *item);

static void print_item(dump_new_writer *writer, const items_menu *menu, const void *record) {
    const items_item *item = record;
    (void)menu;
    dump_new_begin(writer, "pos.item");
    dump_new_unsigned(writer, "key", item->key);
    item_fields(writer, item);
    dump_new_text(writer, "inv", item->inv, sizeof item->inv);
    dump_new_text(writer, "name", item->name, sizeof item->name);
    dump_new_end(writer);
}

static void print_change(dump_new_writer *writer, const items_menu *menu, const void *record) {
    const items_change *change = record;
    (void)menu;
    dump_new_begin(writer, "pos.change");
    dump_new_unsigned(writer, "change", change->change);
    dump_new_unsigned(writer, "rev", change->rev);
    dump_new_unsigned(writer, "key", change->key);
    dump_new_signed(writer, "price", change->price_cents);
    dump_new_unsigned(writer, "group", change->group);
    dump_new_unsigned(writer, "tax_group", change->tax_group);
    dump_new_unsigned(writer, "unit", change->unit);
    dump_new_unsigned(writer, "kind", change->kind);
    dump_new_unsigned(writer, "state", change->state);
    dump_new_unsigned(writer, "mask", change->mask);
    dump_new_unsigned(writer, "forbid", change->forbid);
    dump_new_text(writer, "name", change->name, sizeof change->name);
    dump_new_text(writer, "reason", change->reason, sizeof change->reason);
    dump_new_end(writer);
}

static void category_codes(dump_new_writer *writer, const items_category_entry *entry) {
    dump_new_unsigned(writer, "key", entry->key);
    dump_new_signed(writer, "order", entry->order);
    dump_new_unsigned(writer, "stand", entry->stand);
    dump_new_unsigned(writer, "change", entry->change);
    dump_new_unsigned(writer, "rev", entry->rev);
    dump_new_unsigned(writer, "want_order", entry->want_order);
    dump_new_unsigned(writer, "flags", entry->flags);
    dump_new_unsigned(writer, "kind", entry->kind);
    dump_new_unsigned(writer, "state", entry->state);
    dump_new_unsigned(writer, "mask", entry->mask);
}

static void print_category(dump_new_writer *writer, const items_category_entry *entry, uint32_t group) {
    dump_new_begin(writer, "pos.category");
    dump_new_unsigned(writer, "group", group);
    category_codes(writer, entry);
    dump_new_text(writer, "stand_name", entry->stand_name, sizeof entry->stand_name);
    dump_new_text(writer, "want_name", entry->want_name, sizeof entry->want_name);
    dump_new_text(writer, "reason", entry->reason, sizeof entry->reason);
    dump_new_end(writer);
}

static void print_group(dump_new_writer *writer, const items_menu *menu, const void *record) {
    const pos_group *group = record;
    const items_category_entry *entry = &menu->categories.entries[group - menu->groups];
    dump_new_begin(writer, "pos.group");
    dump_new_unsigned(writer, "group", group->group);
    dump_new_unsigned(writer, "flags", group->flags);
    dump_new_text(writer, "name", group->name, sizeof group->name);
    dump_new_end(writer);
    print_category(writer, entry, group->group);
}

static void print_walk(dump_new_writer *writer, const items_menu *menu, const dump_money_walk *walk, pos_printer print) {
    const void *item = dump_money_walk_next(walk, NULL);
    while (item != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print(writer, menu, item);
        item = dump_money_walk_next(walk, item);
    }
}

static void print_counts(dump_new_writer *writer, const items_menu *menu) {
    dump_new_begin(writer, "pos.counts");
    dump_new_unsigned(writer, "items", menu->n_items);
    dump_new_unsigned(writer, "groups", menu->n_groups);
    dump_new_unsigned(writer, "changes", menu->n_changes);
    dump_new_unsigned(writer, "rejected", menu->n_rejected);
    dump_new_unsigned(writer, "unapplied", menu->n_unapplied);
    dump_new_unsigned(writer, "next_key", menu->next_key);
    dump_new_unsigned(writer, "next_change", menu->next_change);
    dump_new_unsigned(writer, "category_next_key", menu->categories.next_key);
    dump_new_unsigned(writer, "category_next_change", menu->categories.next_change);
    dump_new_unsigned(writer, "category_changes", menu->categories.n_changes);
    dump_new_end(writer);
}

void dump_money_pos(dump_new_writer *writer) {
    const items_menu *menu = dump_new_state_of(writer, "pos.menu", sizeof(items_menu));
    dump_money_walk items;
    dump_money_walk groups;
    dump_money_walk changes;
    if (menu == NULL) return;
    items = (dump_money_walk){menu->items, sizeof menu->items[0], POS_ITEMS_CAP, item_used, item_order};
    groups = (dump_money_walk){menu->groups, sizeof menu->groups[0], POS_GROUPS_CAP, group_used, group_order};
    changes = (dump_money_walk){menu->changes, sizeof menu->changes[0], POS_CHANGES_CAP, change_used, change_order};
    print_walk(writer, menu, &items, print_item);
    print_walk(writer, menu, &groups, print_group);
    print_walk(writer, menu, &changes, print_change);
    print_counts(writer, menu);
}
