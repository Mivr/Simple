#include "systems/outside/shared/outside_money/outside_money.h"
#include "tools/dump/new/dump_new.h"

static void print_item(dump_new_writer *writer, const outside_money_item *item) {
    dump_new_begin(writer, "outside_money.item");
    dump_new_unsigned(writer, "key", item->key);
    dump_new_unsigned(writer, "pos_id", item->pos_id);
    dump_new_unsigned(writer, "flags", item->flags);
    dump_new_text(writer, "inv", item->inv, sizeof item->inv);
    dump_new_end(writer);
}

static void category_codes(dump_new_writer *writer, const outside_money_category *entry) {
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

static void print_group(dump_new_writer *writer, const pos_group *group, const outside_money_category *entry) {
    dump_new_begin(writer, "outside_money.group");
    dump_new_unsigned(writer, "group", group->group);
    dump_new_unsigned(writer, "flags", group->flags);
    dump_new_text(writer, "name", group->name, sizeof group->name);
    dump_new_end(writer);
    dump_new_begin(writer, "outside_money.category");
    dump_new_unsigned(writer, "group", group->group);
    category_codes(writer, entry);
    dump_new_text(writer, "stand_name", entry->stand_name, sizeof entry->stand_name);
    dump_new_text(writer, "want_name", entry->want_name, sizeof entry->want_name);
    dump_new_text(writer, "reason", entry->reason, sizeof entry->reason);
    dump_new_end(writer);
}

static void print_change(dump_new_writer *writer, const outside_money_change *change) {
    dump_new_begin(writer, "outside_money.change");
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

static void print_pos(dump_new_writer *writer, const outside_money_pos *pos) {
    for (size_t index = 0; index < POS_ITEMS_CAP; index++) {
        if (pos->items[index].key != 0) print_item(writer, &pos->items[index]);
    }
    for (size_t index = 0; index < POS_GROUPS_CAP; index++) {
        if (pos->groups[index].group != 0) print_group(writer, &pos->groups[index], &pos->categories[index]);
    }
    for (size_t index = 0; index < POS_CHANGES_CAP; index++) {
        if (pos->changes[index].change != 0) print_change(writer, &pos->changes[index]);
    }
}

static void print_receipt(dump_new_writer *writer, const money_sales_receipt *kept) {
    dump_new_begin(writer, "outside_money.receipt");
    dump_new_unsigned(writer, "receipt", kept->receipt);
    dump_new_signed(writer, "night", kept->night);
    dump_new_signed(writer, "complete", kept->complete_utc);
    dump_new_signed(writer, "cash", kept->cash_cents);
    dump_new_signed(writer, "card", kept->card_cents);
    dump_new_signed(writer, "other", kept->other_cents);
    dump_new_signed(writer, "tip", kept->tip_cents);
    dump_new_unsigned(writer, "register", kept->reg);
    dump_new_unsigned(writer, "status", kept->status);
    dump_new_unsigned(writer, "kind", kept->kind);
    dump_new_end(writer);
}

static void print_night(dump_new_writer *writer, const char *key, int32_t night) {
    dump_new_begin(writer, key);
    dump_new_signed(writer, "night", night);
    dump_new_end(writer);
}

static uint32_t bounded(uint32_t count, uint32_t capacity) {
    return count < capacity ? count : capacity;
}

static void print_wallet(dump_new_writer *writer, const bank_wallet_balance *balance) {
    dump_new_begin(writer, "outside_money.wallet");
    dump_new_unsigned(writer, "wallet", balance->wallet);
    dump_new_signed(writer, "amount", balance->amount_cents);
    dump_new_signed(writer, "available", balance->available_cents);
    dump_new_signed(writer, "overdraft", balance->overdraft_cents);
    dump_new_signed(writer, "changed", balance->changed_utc);
    dump_new_unsigned(writer, "currency", balance->currency);
    dump_new_unsigned(writer, "primary", balance->primary);
    dump_new_end(writer);
}

static void print_sales(dump_new_writer *writer, const outside_money_money *money) {
    uint32_t kept = bounded(money->sales.n_kept, OUTSIDE_MONEY_KEPT_CAP);
    uint32_t sales_nights = bounded(money->sales.n_nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP);
    uint32_t card_nights = bounded(money->card.n_nights, OUTSIDE_MONEY_CARD_NIGHTS_CAP);
    uint32_t wallets = bounded(money->wallet.n_wallets, OUTSIDE_MONEY_WALLETS_CAP);
    for (uint32_t index = 0; index < kept; index++) print_receipt(writer, &money->sales.kept[index]);
    for (uint32_t index = 0; index < sales_nights; index++) print_night(writer, "outside_money.sales_night", money->sales.nights[index]);
    for (uint32_t index = 0; index < card_nights; index++) print_night(writer, "outside_money.card_night", money->card.nights[index]);
    for (uint32_t index = 0; index < wallets; index++) print_wallet(writer, &money->wallet.wallets[index]);
}

static void print_counts(dump_new_writer *writer, const outside_money_money *money) {
    dump_new_begin(writer, "outside_money.counts");
    dump_new_unsigned(writer, "items", money->pos.n_items);
    dump_new_unsigned(writer, "groups", money->pos.n_groups);
    dump_new_unsigned(writer, "changes", money->pos.n_changes);
    dump_new_unsigned(writer, "unapplied", money->pos.n_unapplied);
    dump_new_unsigned(writer, "kept", money->sales.n_kept);
    dump_new_signed(writer, "sales_taken_up_to", money->sales.taken_up_to_utc);
    dump_new_unsigned(writer, "sales_rejected", money->sales.n_rejected);
    dump_new_signed(writer, "card_taken_up_to", money->card.taken_up_to_utc);
    dump_new_signed(writer, "card_newest", money->card.newest_utc);
    dump_new_unsigned(writer, "card_rejected", money->card.n_rejected);
    dump_new_unsigned(writer, "wallets", money->wallet.n_wallets);
    dump_new_signed(writer, "newest_txn", money->wallet.newest_txn_utc);
    dump_new_unsigned(writer, "wallet_rejected", money->wallet.n_rejected);
    dump_new_end(writer);
}

void dump_new_outside_money(dump_new_writer *writer) {
    const outside_money_money *money = dump_new_state_of(writer, "outside.money", sizeof(outside_money_money));
    if (money == NULL) return;
    print_pos(writer, &money->pos);
    print_sales(writer, money);
    print_counts(writer, money);
}
