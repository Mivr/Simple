#ifndef TOOLS_CONVERT_MONEY_OLD_OLD_POS_H
#define TOOLS_CONVERT_MONEY_OLD_OLD_POS_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_POS_VERSION = 1,
    OLD_POS_ITEM_GROUPS = 4,
    OLD_POS_NAME_BYTES = 56,
    OLD_POS_INV_BYTES = 20,
    OLD_POS_REASON_BYTES = 64,
    OLD_POS_STAND_BYTES = 52,
    OLD_POS_FACTS = 17
};

enum {
    OLD_POS_PUT_ITEM = 0x0700,
    OLD_POS_REQUEST_CATEGORY_DISCARD = 0x070F,
    OLD_POS_ITEM_SET = 0x0740,
    OLD_POS_ITEM_NAMED = 0x0741,
    OLD_POS_ITEM_GONE = 0x0742,
    OLD_POS_ITEM_DROPPED = 0x0743,
    OLD_POS_GROUP_SET = 0x0744,
    OLD_POS_GROUP_DROPPED = 0x0745,
    OLD_POS_CHANGE_SET = 0x0746,
    OLD_POS_CHANGE_NAMED = 0x0747,
    OLD_POS_CHANGE_APPLIED = 0x0748,
    OLD_POS_CHANGE_FAILED = 0x0749,
    OLD_POS_REJECTED = 0x074A,
    OLD_POS_CATEGORY_SET = 0x074B,
    OLD_POS_CATEGORY_GONE = 0x074C,
    OLD_POS_CATEGORY_CHANGE_SET = 0x074D,
    OLD_POS_CATEGORY_APPLIED = 0x074E,
    OLD_POS_CATEGORY_FAILED = 0x074F,
    OLD_POS_CATEGORY_DROPPED = 0x0750
};

typedef struct old_pos_item_set_t {
    uint32_t key;
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[OLD_POS_ITEM_GROUPS];
    uint8_t n_groups;
    uint8_t status;
    uint8_t forbid;
    uint8_t flags;
    char inv[OLD_POS_INV_BYTES];
    uint32_t reserved;
} old_pos_item_set_t;

typedef struct old_pos_item_named_t {
    uint32_t key;
    uint8_t flags;
    uint8_t reserved[3];
    char name[OLD_POS_NAME_BYTES];
} old_pos_item_named_t;

typedef struct old_pos_group_t {
    uint32_t group;
    uint8_t flags;
    uint8_t reserved[3];
    char name[OLD_POS_NAME_BYTES];
} old_pos_group_t;

typedef struct old_pos_key_t {
    uint32_t key;
    uint32_t reserved;
} old_pos_key_t;

typedef struct old_pos_group_id_t {
    uint32_t group;
    uint32_t reserved;
} old_pos_group_id_t;

typedef struct old_pos_failure_t {
    uint32_t change;
    uint32_t rev;
    char reason[OLD_POS_REASON_BYTES];
} old_pos_failure_t;

typedef struct old_pos_change_set_t {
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
} old_pos_change_set_t;

typedef struct old_pos_change_named_t {
    uint32_t change;
    uint32_t reserved;
    char name[OLD_POS_NAME_BYTES];
} old_pos_change_named_t;

typedef struct old_pos_change_applied_t {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    uint32_t pos_id;
    uint8_t outcome;
    uint8_t reserved[7];
} old_pos_change_applied_t;

typedef struct old_pos_rejected_t {
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t key;
    uint32_t other;
    uint32_t change;
    uint32_t pos_id;
    uint32_t reserved2;
} old_pos_rejected_t;

typedef struct old_pos_category_set_t {
    uint32_t group;
    int32_t order;
    uint32_t stand;
    uint8_t flags;
    uint8_t reserved[3];
    char stand_name[OLD_POS_STAND_BYTES];
} old_pos_category_set_t;

typedef struct old_pos_category_change_set_t {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint16_t order;
    uint8_t kind;
    uint8_t mask;
    char name[OLD_POS_NAME_BYTES];
} old_pos_category_change_set_t;

typedef struct old_pos_category_applied_t {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint32_t pos_group;
    uint8_t outcome;
    uint8_t reserved[7];
} old_pos_category_applied_t;

_Static_assert(sizeof(old_pos_item_set_t) == 64, "the old item is 64 bytes");
_Static_assert(offsetof(old_pos_item_set_t, groups) == 20, "old_pos_item_set_t.groups is at 20");
_Static_assert(offsetof(old_pos_item_set_t, inv) == 40, "old_pos_item_set_t.inv is at 40");
_Static_assert(sizeof(old_pos_item_named_t) == 64, "the old item name is 64 bytes");
_Static_assert(offsetof(old_pos_item_named_t, name) == 8, "old_pos_item_named_t.name is at 8");
_Static_assert(sizeof(old_pos_group_t) == 64, "the old group is 64 bytes");
_Static_assert(sizeof(old_pos_key_t) == 8, "the old item key is 8 bytes");
_Static_assert(sizeof(old_pos_group_id_t) == 8, "the old group id is 8 bytes");
_Static_assert(sizeof(old_pos_failure_t) == 72, "the old failure is 72 bytes");
_Static_assert(sizeof(old_pos_change_set_t) == 32, "the old change is 32 bytes");
_Static_assert(offsetof(old_pos_change_set_t, kind) == 28, "old_pos_change_set_t.kind is at 28");
_Static_assert(sizeof(old_pos_change_named_t) == 64, "the old change name is 64 bytes");
_Static_assert(sizeof(old_pos_change_applied_t) == 24, "the old applied change is 24 bytes");
_Static_assert(sizeof(old_pos_rejected_t) == 24, "the old pos rejection is 24 bytes");
_Static_assert(offsetof(old_pos_rejected_t, key) == 4, "old_pos_rejected_t.key is at 4");
_Static_assert(sizeof(old_pos_category_set_t) == 68, "the old category is 68 bytes");
_Static_assert(offsetof(old_pos_category_set_t, stand_name) == 16, "old_pos_category_set_t.stand_name is at 16");
_Static_assert(sizeof(old_pos_category_change_set_t) == 72, "the old category change is 72 bytes");
_Static_assert(offsetof(old_pos_category_change_set_t, name) == 16, "old_pos_category_change_set_t.name is at 16");
_Static_assert(sizeof(old_pos_category_applied_t) == 24, "the old applied category is 24 bytes");

#endif
