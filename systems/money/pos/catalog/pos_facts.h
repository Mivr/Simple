#ifndef SYSTEMS_MONEY_POS_CATALOG_POS_FACTS_H
#define SYSTEMS_MONEY_POS_CATALOG_POS_FACTS_H

#include <stddef.h>
#include <stdint.h>
#include "systems/money/pos/catalog/pos_limits.h"

typedef struct pos_put_item {
    uint32_t pos_id;
    uint32_t prev_pos_id;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[4];
    uint8_t n_groups;
    uint8_t status;
    uint8_t forbid;
    uint8_t flags;
    char inv[POS_INV_BYTES];
    uint32_t reserved;
} pos_put_item;

typedef struct pos_item_set {
    uint32_t key;
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[4];
    uint8_t n_groups;
    uint8_t status;
    uint8_t forbid;
    uint8_t flags;
    char inv[POS_INV_BYTES];
    uint32_t reserved;
} pos_item_set;

typedef struct pos_put_name {
    uint32_t pos_id;
    uint8_t flags;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_put_name;

typedef struct pos_item_named {
    uint32_t key;
    uint8_t flags;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_item_named;

typedef struct pos_group {
    uint32_t group;
    uint8_t flags;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_group;

typedef struct pos_pull_complete {
    uint32_t last_pos_id;
    uint32_t count;
} pos_pull_complete;

typedef struct pos_key {
    uint32_t key;
    uint32_t reserved;
} pos_key;

typedef struct pos_group_id {
    uint32_t group;
    uint32_t reserved;
} pos_group_id;

typedef struct pos_change_done {
    uint32_t change;
    uint32_t rev;
    uint32_t pos_id;
    uint32_t reserved;
} pos_change_done;

typedef struct pos_failure {
    uint32_t change;
    uint32_t rev;
    char reason[POS_REASON_BYTES];
} pos_failure;

typedef struct pos_change_set {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    int32_t price_cents;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t kind;
    uint8_t mask;
    uint8_t forbid;
    uint8_t reserved;
} pos_change_set;

typedef struct pos_change_named {
    uint32_t change;
    uint32_t reserved;
    char name[POS_NAME_BYTES];
} pos_change_named;

typedef struct pos_change_applied {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    uint32_t pos_id;
    uint8_t outcome;
    uint8_t reserved[7];
} pos_change_applied;

typedef struct pos_rejected {
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t key;
    uint32_t other;
    uint32_t change;
    uint32_t pos_id;
    uint32_t reserved2;
} pos_rejected;

typedef struct pos_put_category {
    uint32_t group;
    uint32_t prev_group;
    int32_t order;
    uint32_t stand;
    uint8_t flags;
    uint8_t reserved[3];
    char stand_name[POS_STAND_BYTES];
} pos_put_category;

typedef struct pos_categories_complete {
    uint32_t last_group;
    uint32_t count;
} pos_categories_complete;

typedef struct pos_category_done {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint32_t reserved;
} pos_category_done;

typedef struct pos_category_set {
    uint32_t group;
    int32_t order;
    uint32_t stand;
    uint8_t flags;
    uint8_t reserved[3];
    char stand_name[POS_STAND_BYTES];
} pos_category_set;

typedef struct pos_category_change_set {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint16_t order;
    uint8_t kind;
    uint8_t mask;
    char name[POS_NAME_BYTES];
} pos_category_change_set;

typedef struct pos_category_applied {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint32_t pos_group;
    uint8_t outcome;
    uint8_t reserved[7];
} pos_category_applied;

_Static_assert(sizeof(pos_put_item) == 64, "pos_put_item is 64 bytes");
_Static_assert(offsetof(pos_put_item, inv) == 40, "pos_put_item.inv is at 40");
_Static_assert(offsetof(pos_put_item, reserved) == 60, "pos_put_item.reserved is at 60");
_Static_assert(sizeof(pos_item_set) == 64, "pos_item_set is 64 bytes");
_Static_assert(offsetof(pos_item_set, inv) == 40, "pos_item_set.inv is at 40");
_Static_assert(offsetof(pos_item_set, reserved) == 60, "pos_item_set.reserved is at 60");
_Static_assert(sizeof(pos_put_name) == 64, "pos_put_name is 64 bytes");
_Static_assert(offsetof(pos_put_name, reserved) == 5, "pos_put_name.reserved is at 5");
_Static_assert(offsetof(pos_put_name, name) == 8, "pos_put_name.name is at 8");
_Static_assert(sizeof(pos_item_named) == 64, "pos_item_named is 64 bytes");
_Static_assert(offsetof(pos_item_named, reserved) == 5, "pos_item_named.reserved is at 5");
_Static_assert(offsetof(pos_item_named, name) == 8, "pos_item_named.name is at 8");
_Static_assert(sizeof(pos_group) == 64, "pos_group is 64 bytes");
_Static_assert(offsetof(pos_group, reserved) == 5, "pos_group.reserved is at 5");
_Static_assert(offsetof(pos_group, name) == 8, "pos_group.name is at 8");
_Static_assert(sizeof(pos_pull_complete) == 8, "pos_pull_complete is 8 bytes");
_Static_assert(sizeof(pos_key) == 8, "pos_key is 8 bytes");
_Static_assert(sizeof(pos_group_id) == 8, "pos_group_id is 8 bytes");
_Static_assert(sizeof(pos_change_done) == 16, "pos_change_done is 16 bytes");
_Static_assert(offsetof(pos_change_done, pos_id) == 8, "pos_change_done.pos_id is at 8");
_Static_assert(offsetof(pos_change_done, reserved) == 12, "pos_change_done.reserved is at 12");
_Static_assert(sizeof(pos_failure) == 72, "pos_failure is 72 bytes");
_Static_assert(offsetof(pos_failure, rev) == 4, "pos_failure.rev is at 4");
_Static_assert(offsetof(pos_failure, reason) == 8, "pos_failure.reason is at 8");
_Static_assert(sizeof(pos_change_set) == 32, "pos_change_set is 32 bytes");
_Static_assert(offsetof(pos_change_set, forbid) == 30, "pos_change_set.forbid is at 30");
_Static_assert(offsetof(pos_change_set, reserved) == 31, "pos_change_set.reserved is at 31");
_Static_assert(sizeof(pos_change_named) == 64, "pos_change_named is 64 bytes");
_Static_assert(offsetof(pos_change_named, reserved) == 4, "pos_change_named.reserved is at 4");
_Static_assert(offsetof(pos_change_named, name) == 8, "pos_change_named.name is at 8");
_Static_assert(sizeof(pos_change_applied) == 24, "pos_change_applied is 24 bytes");
_Static_assert(offsetof(pos_change_applied, outcome) == 16, "pos_change_applied.outcome is at 16");
_Static_assert(offsetof(pos_change_applied, reserved) == 17, "pos_change_applied.reserved is at 17");
_Static_assert(sizeof(pos_rejected) == 24, "pos_rejected is 24 bytes");
_Static_assert(offsetof(pos_rejected, pos_id) == 16, "pos_rejected.pos_id is at 16");
_Static_assert(offsetof(pos_rejected, reserved2) == 20, "pos_rejected.reserved2 is at 20");
_Static_assert(sizeof(pos_put_category) == 72, "pos_put_category is 72 bytes");
_Static_assert(offsetof(pos_put_category, reserved) == 17, "pos_put_category.reserved is at 17");
_Static_assert(offsetof(pos_put_category, stand_name) == 20, "pos_put_category.stand_name is at 20");
_Static_assert(sizeof(pos_categories_complete) == 8, "pos_categories_complete is 8 bytes");
_Static_assert(sizeof(pos_category_done) == 16, "pos_category_done is 16 bytes");
_Static_assert(offsetof(pos_category_done, group) == 8, "pos_category_done.group is at 8");
_Static_assert(offsetof(pos_category_done, reserved) == 12, "pos_category_done.reserved is at 12");
_Static_assert(sizeof(pos_category_set) == 68, "pos_category_set is 68 bytes");
_Static_assert(offsetof(pos_category_set, reserved) == 13, "pos_category_set.reserved is at 13");
_Static_assert(offsetof(pos_category_set, stand_name) == 16, "pos_category_set.stand_name is at 16");
_Static_assert(sizeof(pos_category_change_set) == 72, "pos_category_change_set is 72 bytes");
_Static_assert(offsetof(pos_category_change_set, mask) == 15, "pos_category_change_set.mask is at 15");
_Static_assert(offsetof(pos_category_change_set, name) == 16, "pos_category_change_set.name is at 16");
_Static_assert(sizeof(pos_category_applied) == 24, "pos_category_applied is 24 bytes");
_Static_assert(offsetof(pos_category_applied, outcome) == 16, "pos_category_applied.outcome is at 16");
_Static_assert(offsetof(pos_category_applied, reserved) == 17, "pos_category_applied.reserved is at 17");

#endif
