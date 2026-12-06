#ifndef SYSTEMS_MONEY_POS_ITEMS_ITEMS_H
#define SYSTEMS_MONEY_POS_ITEMS_ITEMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum { ITEMS_GONE_PER_PUT = 6, ITEMS_GONE_PER_PULL = 8 };

enum { ITEMS_LAST_NONE = 0, ITEMS_LAST_APPLIED = 1, ITEMS_LAST_OUTSIDE = 2 };

enum { ITEMS_SALE_ON = 1, ITEMS_SALE_RETIRED = 2, ITEMS_SALE_DELETED = 3, ITEMS_SALE_GONE = 4 };

enum { ITEMS_SYNC_ON_POS = 1, ITEMS_SYNC_WAITING = 2, ITEMS_SYNC_FAILED = 3, ITEMS_SYNC_NONE = 4 };

typedef struct items_item {
    uint32_t key;
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[POS_ITEM_GROUPS];
    uint8_t n_groups;
    uint8_t status;
    uint8_t forbid;
    uint8_t flags;
    uint8_t last;
    uint8_t reserved[3];
    char inv[POS_INV_BYTES];
    char name[POS_NAME_BYTES];
} items_item;

typedef struct items_change {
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
} items_change;

typedef struct items_category_entry {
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
} items_category_entry;

typedef struct items_categories {
    items_category_entry entries[POS_GROUPS_CAP];
    uint32_t next_key;
    uint32_t next_change;
    uint32_t n_changes;
    uint32_t reserved;
} items_categories;

typedef struct items_menu {
    items_item items[POS_ITEMS_CAP];
    pos_group groups[POS_GROUPS_CAP];
    items_change changes[POS_CHANGES_CAP];
    uint32_t next_key;
    uint32_t next_change;
    uint32_t n_items;
    uint32_t n_groups;
    uint32_t n_changes;
    uint32_t n_rejected;
    uint32_t n_unapplied;
    uint32_t reserved;
    items_categories categories;
} items_menu;

typedef struct items_state {
    items_menu menu;
} items_state;

_Static_assert(sizeof(items_item) == 120, "an item entry is 120 bytes");
_Static_assert(offsetof(items_item, inv) == 44, "items_item has no implicit padding");
_Static_assert(offsetof(items_item, name) == 64, "items_item has no implicit padding");
_Static_assert(sizeof(items_change) == 152, "a change entry is 152 bytes");
_Static_assert(offsetof(items_change, name) == 32, "items_change has no implicit padding");
_Static_assert(offsetof(items_change, reason) == 88, "items_change has no implicit padding");
_Static_assert(sizeof(items_category_entry) == 200, "a category entry is 200 bytes");
_Static_assert(offsetof(items_category_entry, want_order) == 20, "items_category_entry has no implicit padding");
_Static_assert(offsetof(items_category_entry, stand_name) == 28, "items_category_entry has no implicit padding");
_Static_assert(offsetof(items_category_entry, want_name) == 80, "items_category_entry has no implicit padding");
_Static_assert(offsetof(items_category_entry, reason) == 136, "items_category_entry has no implicit padding");
_Static_assert(sizeof(items_categories) == 12816, "the category part is 12,816 bytes");
_Static_assert(offsetof(items_menu, groups) == 61440, "items_menu has no implicit padding");
_Static_assert(offsetof(items_menu, changes) == 65536, "items_menu has no implicit padding");
_Static_assert(offsetof(items_menu, next_key) == 104448, "items_menu has no implicit padding");
_Static_assert(offsetof(items_menu, categories) == 104480, "the category part follows the product part");
_Static_assert(sizeof(items_menu) == 117296, "the menu selector is 117,296 bytes");

typedef struct items_view {
    uint32_t key;
    uint32_t pos_id;
    uint32_t change;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[POS_ITEM_GROUPS];
    uint8_t n_groups;
    uint8_t sale;
    uint8_t sync;
    uint8_t last;
    uint8_t flags;
    core_str_t name;
    core_str_t inv;
    core_str_t reason;
} items_view;

typedef struct items_change_info {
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
} items_change_info;

typedef struct items_group_info {
    uint32_t group;
    uint32_t on_sale;
    uint32_t retired;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t flags;
    core_str_t name;
} items_group_info;

typedef struct items_query {
    uint32_t group;
    bool include_retired;
    core_str_t search;
} items_query;

typedef struct items_category_info {
    uint32_t group;
    uint32_t key;
    uint32_t change;
    uint32_t rev;
    int32_t order;
    uint32_t stand;
    uint32_t on_sale;
    uint32_t retired;
    uint32_t deleted;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t flags;
    uint8_t name_flags;
    uint8_t sync;
    uint8_t kind;
    uint8_t state;
    uint8_t mask;
    bool order_known;
    bool empty;
    core_str_t name;
    core_str_t stand_name;
    core_str_t reason;
} items_category_info;

extern const ev_module items_module;

bool items_menu_read(const items_menu *menu);
uint32_t items_key_of_pos_id(const items_menu *menu, uint32_t pos_id);
bool items_item_view(const items_menu *menu, uint32_t key, items_view *out);
size_t items_list(const items_menu *menu, const items_query *query, uint32_t *keys, size_t cap);

core_str_t items_group_name(const items_menu *menu, uint32_t group);
uint32_t items_group_by_name(const items_menu *menu, core_str_t name);
bool items_group_describe(const items_menu *menu, uint32_t group, items_group_info *out);
size_t items_group_list(const items_menu *menu, uint32_t *groups, size_t cap);
bool items_group_is_local(uint32_t group);

bool items_change_of(const items_menu *menu, uint32_t key, items_change_info *out);
bool items_change_get(const items_menu *menu, uint32_t change, items_change_info *out);
size_t items_changes(const items_menu *menu, uint32_t *changes, size_t cap);
void items_change_counts(const items_menu *menu, uint32_t *waiting, uint32_t *failed);

bool items_category_describe(const items_menu *menu, uint32_t group, items_category_info *out);
uint32_t items_category_of_key(const items_menu *menu, uint32_t key);
void items_category_change_counts(const items_menu *menu, uint32_t *waiting, uint32_t *failed);

bool items_text_ok(const char *text, size_t bytes);
bool items_fold_equal(core_str_t left, core_str_t right);

#endif
