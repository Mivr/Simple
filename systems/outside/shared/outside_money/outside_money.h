#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_OUTSIDE_MONEY_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_OUTSIDE_MONEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum {
    OUTSIDE_MONEY_KEPT_CAP = 4096,
    OUTSIDE_MONEY_SALES_NIGHTS_CAP = 1024,
    OUTSIDE_MONEY_CARD_NIGHTS_CAP = 2048,
    OUTSIDE_MONEY_WALLETS_CAP = 8,
    OUTSIDE_MONEY_UTC_OFFSET_S = 7200,
    OUTSIDE_MONEY_ITEM_BYTES = 32,
    OUTSIDE_MONEY_POS_BYTES = 72208,
    OUTSIDE_MONEY_SALES_BYTES = 167960,
    OUTSIDE_MONEY_CARD_BYTES = 8216,
    OUTSIDE_MONEY_WALLET_BYTES = 400,
    OUTSIDE_MONEY_STATE_BYTES = 248784
};

typedef struct outside_money_item {
    uint32_t key;
    uint32_t pos_id;
    uint8_t flags;
    uint8_t reserved[3];
    char inv[POS_INV_BYTES];
} outside_money_item;

typedef struct outside_money_change {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    int32_t price_cents;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t kind;
    uint8_t state;
    uint8_t mask;
    uint8_t forbid;
    char name[POS_NAME_BYTES];
    char reason[POS_REASON_BYTES];
} outside_money_change;

typedef struct outside_money_category {
    uint32_t key;
    int32_t order;
    uint32_t stand;
    uint32_t change;
    uint32_t rev;
    uint16_t want_order;
    uint8_t flags;
    uint8_t kind;
    uint8_t state;
    uint8_t mask;
    uint8_t reserved[2];
    char stand_name[POS_STAND_BYTES];
    char want_name[POS_NAME_BYTES];
    char reason[POS_REASON_BYTES];
} outside_money_category;

typedef struct outside_money_pos {
    outside_money_item items[POS_ITEMS_CAP];
    pos_group groups[POS_GROUPS_CAP];
    outside_money_category categories[POS_GROUPS_CAP];
    outside_money_change changes[POS_CHANGES_CAP];
    uint32_t n_items;
    uint32_t n_groups;
    uint32_t n_changes;
    uint32_t n_unapplied;
} outside_money_pos;

typedef struct outside_money_sales {
    money_sales_receipt kept[OUTSIDE_MONEY_KEPT_CAP];
    int32_t nights[OUTSIDE_MONEY_SALES_NIGHTS_CAP];
    int64_t taken_up_to_utc;
    uint32_t n_nights;
    uint32_t n_kept;
    uint32_t kept_next;
    uint32_t n_rejected;
} outside_money_sales;

typedef struct outside_money_card {
    int32_t nights[OUTSIDE_MONEY_CARD_NIGHTS_CAP];
    int64_t taken_up_to_utc;
    int64_t newest_utc;
    uint32_t n_nights;
    uint32_t n_rejected;
} outside_money_card;

typedef struct outside_money_wallet {
    bank_wallet_balance wallets[OUTSIDE_MONEY_WALLETS_CAP];
    int64_t newest_txn_utc;
    uint32_t n_wallets;
    uint32_t n_rejected;
} outside_money_wallet;

typedef struct outside_money_money {
    outside_money_pos pos;
    outside_money_sales sales;
    outside_money_card card;
    outside_money_wallet wallet;
} outside_money_money;

typedef struct outside_money_state {
    outside_money_money money;
} outside_money_state;

_Static_assert(sizeof(outside_money_item) == OUTSIDE_MONEY_ITEM_BYTES, "an item row is 32 bytes");
_Static_assert(offsetof(outside_money_item, inv) == 12, "outside_money_item has no implicit padding");
_Static_assert(sizeof(outside_money_change) == 152, "a change entry is 152 bytes, as the owner's");
_Static_assert(offsetof(outside_money_change, reason) == 88, "outside_money_change has no implicit padding");
_Static_assert(sizeof(outside_money_category) == 200, "a category entry is 200 bytes, as the owner's");
_Static_assert(offsetof(outside_money_category, want_name) == 80, "outside_money_category has no implicit padding");
_Static_assert(sizeof(outside_money_pos) == OUTSIDE_MONEY_POS_BYTES, "the pos part is 72,208 bytes");
_Static_assert(offsetof(outside_money_sales, taken_up_to_utc) == 167936, "outside_money_sales has no implicit padding");
_Static_assert(sizeof(outside_money_sales) == OUTSIDE_MONEY_SALES_BYTES, "the sales part is 167,960 bytes");
_Static_assert(sizeof(outside_money_card) == OUTSIDE_MONEY_CARD_BYTES, "the card part is 8,216 bytes");
_Static_assert(sizeof(outside_money_wallet) == OUTSIDE_MONEY_WALLET_BYTES, "the wallet part is 400 bytes");
_Static_assert(offsetof(outside_money_money, sales) == OUTSIDE_MONEY_POS_BYTES, "the sales part follows the pos part");
_Static_assert(sizeof(outside_money_money) == OUTSIDE_MONEY_STATE_BYTES, "the selector is 248,784 bytes");
_Static_assert(sizeof(outside_money_state) == OUTSIDE_MONEY_STATE_BYTES, "the module state is the selector");

typedef struct outside_money_change_info {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t kind;
    uint8_t state;
    uint8_t mask;
    uint8_t forbid;
    core_str_t name;
    core_str_t inv;
    core_str_t reason;
} outside_money_change_info;

typedef struct outside_money_push {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    int32_t order;
    uint8_t kind;
    uint8_t state;
    uint8_t mask;
    bool send_order;
    bool pushable;
    core_str_t name;
} outside_money_push;

extern const ev_module outside_money_module;

bool outside_money_group_is_local(uint32_t group);
uint32_t outside_money_next_waiting(const outside_money_money *state, uint32_t after);
bool outside_money_change_get(const outside_money_money *state, uint32_t change, outside_money_change_info *result);
void outside_money_change_counts(const outside_money_money *state, uint32_t *waiting, uint32_t *failed);
uint32_t outside_money_category_next_waiting(const outside_money_money *state, uint32_t after);
bool outside_money_category_push(const outside_money_money *state, uint32_t change, outside_money_push *result);
void outside_money_category_change_counts(const outside_money_money *state, uint32_t *waiting, uint32_t *failed);

const money_sales_receipt *outside_money_receipt(const outside_money_money *state, uint32_t receipt);
size_t outside_money_open_receipts(const outside_money_money *state, uint32_t *result, size_t capacity);
int64_t outside_money_sales_taken_up_to(const outside_money_money *state);

int64_t outside_money_card_newest_utc(const outside_money_money *state);
int64_t outside_money_card_taken_up_to(const outside_money_money *state);
const bank_wallet_balance *outside_money_wallet_primary(const outside_money_money *state, uint16_t currency);
int64_t outside_money_wallet_newest_txn_utc(const outside_money_money *state);

#endif
