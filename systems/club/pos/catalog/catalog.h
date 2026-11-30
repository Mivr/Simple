#ifndef CATALOG_H
#define CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    POS_ITEMS_CAP = 512,
    POS_GROUPS_CAP = 64,
    POS_CHANGES_CAP = 256,
    POS_ITEM_GROUPS = 4,
    POS_NAME_BYTES = 56,
    POS_INV_BYTES = 20,
    POS_REASON_BYTES = 64,
    POS_PRICE_MAX_CENTS = 100000,
    POS_MAX_EMIT = 8,
    POS_GONE_PER_PUT = 6,
    POS_GONE_PER_PULL = 8
};

enum {
    POS_PUT_ITEM = CLUB_BASE_POS + CLUB_COMMANDS_AT,
    POS_PUT_ITEM_NAME,
    POS_PUT_GROUP,
    POS_PULL_COMPLETE,
    POS_CHANGE_DONE,
    POS_CHANGE_REFUSED,
    POS_REQUEST_ADD,
    POS_REQUEST_CHANGE,
    POS_ITEM_SET = CLUB_BASE_POS + CLUB_FACTS_AT,
    POS_ITEM_NAMED,
    POS_ITEM_GONE,
    POS_ITEM_DROPPED,
    POS_GROUP_SET,
    POS_GROUP_DROPPED,
    POS_CHANGE_SET,
    POS_CHANGE_NAMED,
    POS_CHANGE_APPLIED,
    POS_CHANGE_FAILED,
    POS_REJECTED
};

enum { POS_STATUS_NORMAL = 0, POS_STATUS_DELETED = 1 };

enum {
    POS_FLAG_NAME_CUT = 1,
    POS_FLAG_INV_CUT = 2,
    POS_FLAG_GROUPS_CUT = 4,
    POS_FLAG_GONE = 8,
    POS_FLAG_PULLED = 16,
    POS_FLAG_LOCAL = 32,
    POS_FLAG_OUTSIDE = 128
};

enum {
    POS_FIELD_NAME = 1,
    POS_FIELD_PRICE = 2,
    POS_FIELD_GROUP = 4,
    POS_FIELD_SALES = 8,
    POS_FIELDS_ALL = 15
};

enum { POS_CHANGE_ADD = 1, POS_CHANGE_UPDATE = 2 };

enum { POS_STATE_WAITING = 1, POS_STATE_FAILED = 2 };

enum { POS_LAST_NONE = 0, POS_LAST_APPLIED = 1, POS_LAST_OUTSIDE = 2 };

enum { POS_APPLIED_DONE = 1, POS_APPLIED_STILL_WAITING = 2 };

enum { POS_SALE_ON = 1, POS_SALE_RETIRED = 2, POS_SALE_DELETED = 3, POS_SALE_GONE = 4 };

enum { POS_SYNC_ON_POS = 1, POS_SYNC_WAITING = 2, POS_SYNC_FAILED = 3, POS_SYNC_NONE = 4 };

enum {
    POS_REJECT_ITEMS_FULL = 1,
    POS_REJECT_GROUPS_FULL = 2,
    POS_REJECT_CHANGES_FULL = 3,
    POS_REJECT_BAD_COMMAND = 4,
    POS_REJECT_BAD_NAME = 5,
    POS_REJECT_BAD_PRICE = 6,
    POS_REJECT_UNKNOWN_ITEM = 7,
    POS_REJECT_UNKNOWN_GROUP = 8,
    POS_REJECT_UNKNOWN_TAX_GROUP = 9,
    POS_REJECT_UNKNOWN_UNIT = 10,
    POS_REJECT_NO_DEFAULTS = 11,
    POS_REJECT_DUPLICATE_NAME = 12,
    POS_REJECT_NOT_ON_POS = 13,
    POS_REJECT_NO_CHANGE = 14,
    POS_REJECT_UNKNOWN_CHANGE = 15,
    POS_REJECT_STALE = 16,
    POS_REJECT_ID_TAKEN = 17
};

typedef struct {
    uint32_t pos_id;
    uint32_t prev_pos_id;
    int32_t price_cents;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[POS_ITEM_GROUPS];
    uint8_t n_groups;
    uint8_t status;
    uint8_t forbid;
    uint8_t flags;
    char inv[POS_INV_BYTES];
    uint32_t reserved;
} pos_put_item_t;

typedef struct {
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
    char inv[POS_INV_BYTES];
    uint32_t reserved;
} pos_item_set_t;

typedef struct {
    uint32_t pos_id;
    uint8_t flags;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_put_name_t;

typedef struct {
    uint32_t key;
    uint8_t flags;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_item_named_t;

typedef struct {
    uint32_t group;
    uint8_t flags;
    uint8_t reserved[3];
    char name[POS_NAME_BYTES];
} pos_group_t;

typedef struct {
    uint32_t last_pos_id;
    uint32_t count;
} pos_pull_complete_t;

typedef struct {
    uint32_t key;
    uint32_t reserved;
} pos_key_t;

typedef struct {
    uint32_t group;
    uint32_t reserved;
} pos_group_id_t;

typedef struct {
    uint32_t change;
    uint32_t rev;
    uint32_t pos_id;
    uint32_t reserved;
} pos_change_done_t;

typedef struct {
    uint32_t change;
    uint32_t rev;
    char reason[POS_REASON_BYTES];
} pos_failure_t;

typedef struct {
    int32_t price_cents;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
    char name[POS_NAME_BYTES];
} pos_request_add_t;

typedef struct {
    uint32_t key;
    int32_t price_cents;
    uint32_t group;
    uint8_t mask;
    uint8_t forbid;
    uint8_t reserved[2];
    char name[POS_NAME_BYTES];
} pos_request_change_t;

typedef struct {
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
} pos_change_set_t;

typedef struct {
    uint32_t change;
    uint32_t reserved;
    char name[POS_NAME_BYTES];
} pos_change_named_t;

typedef struct {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    uint32_t pos_id;
    uint8_t outcome;
    uint8_t reserved[7];
} pos_change_applied_t;

typedef struct {
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
    uint32_t key;
    uint32_t other;
    uint32_t change;
    uint32_t pos_id;
    uint32_t reserved2;
} pos_rejected_t;

_Static_assert(sizeof(pos_put_item_t) == 64, "POS_PUT_ITEM payload is 64 bytes");
_Static_assert(offsetof(pos_put_item_t, groups) == 20, "pos_put_item_t has no implicit padding");
_Static_assert(offsetof(pos_put_item_t, n_groups) == 36, "pos_put_item_t has no implicit padding");
_Static_assert(offsetof(pos_put_item_t, inv) == 40, "pos_put_item_t has no implicit padding");
_Static_assert(offsetof(pos_put_item_t, reserved) == 60, "pos_put_item_t has no implicit padding");
_Static_assert(sizeof(pos_item_set_t) == 64, "POS_ITEM_SET payload is 64 bytes");
_Static_assert(offsetof(pos_item_set_t, groups) == 20, "pos_item_set_t has no implicit padding");
_Static_assert(offsetof(pos_item_set_t, n_groups) == 36, "pos_item_set_t has no implicit padding");
_Static_assert(offsetof(pos_item_set_t, inv) == 40, "pos_item_set_t has no implicit padding");
_Static_assert(offsetof(pos_item_set_t, reserved) == 60, "pos_item_set_t has no implicit padding");
_Static_assert(sizeof(pos_put_name_t) == 64, "POS_PUT_ITEM_NAME payload is 64 bytes");
_Static_assert(offsetof(pos_put_name_t, name) == 8, "pos_put_name_t has no implicit padding");
_Static_assert(sizeof(pos_item_named_t) == 64, "POS_ITEM_NAMED payload is 64 bytes");
_Static_assert(offsetof(pos_item_named_t, name) == 8, "pos_item_named_t has no implicit padding");
_Static_assert(sizeof(pos_group_t) == 64, "POS_PUT_GROUP / POS_GROUP_SET payload is 64 bytes");
_Static_assert(offsetof(pos_group_t, name) == 8, "pos_group_t has no implicit padding");
_Static_assert(sizeof(pos_pull_complete_t) == 8, "POS_PULL_COMPLETE payload is 8 bytes");
_Static_assert(sizeof(pos_key_t) == 8, "POS_ITEM_GONE / POS_ITEM_DROPPED payload is 8 bytes");
_Static_assert(sizeof(pos_group_id_t) == 8, "POS_GROUP_DROPPED payload is 8 bytes");
_Static_assert(sizeof(pos_change_done_t) == 16, "POS_CHANGE_DONE payload is 16 bytes");
_Static_assert(sizeof(pos_failure_t) == 72, "POS_CHANGE_REFUSED / POS_CHANGE_FAILED payload is 72 bytes");
_Static_assert(offsetof(pos_failure_t, reason) == 8, "pos_failure_t has no implicit padding");
_Static_assert(sizeof(pos_request_add_t) == 72, "POS_REQUEST_ADD payload is 72 bytes");
_Static_assert(offsetof(pos_request_add_t, name) == 16, "pos_request_add_t has no implicit padding");
_Static_assert(sizeof(pos_request_change_t) == 72, "POS_REQUEST_CHANGE payload is 72 bytes");
_Static_assert(offsetof(pos_request_change_t, mask) == 12, "pos_request_change_t has no implicit padding");
_Static_assert(offsetof(pos_request_change_t, name) == 16, "pos_request_change_t has no implicit padding");
_Static_assert(sizeof(pos_change_set_t) == 32, "POS_CHANGE_SET payload is 32 bytes");
_Static_assert(offsetof(pos_change_set_t, kind) == 28, "pos_change_set_t has no implicit padding");
_Static_assert(sizeof(pos_change_named_t) == 64, "POS_CHANGE_NAMED payload is 64 bytes");
_Static_assert(offsetof(pos_change_named_t, name) == 8, "pos_change_named_t has no implicit padding");
_Static_assert(sizeof(pos_change_applied_t) == 24, "POS_CHANGE_APPLIED payload is 24 bytes");
_Static_assert(offsetof(pos_change_applied_t, outcome) == 16, "pos_change_applied_t has no implicit padding");
_Static_assert(sizeof(pos_rejected_t) == 24, "POS_REJECTED payload is 24 bytes");
_Static_assert(offsetof(pos_rejected_t, key) == 4, "pos_rejected_t has no implicit padding");
_Static_assert(offsetof(pos_rejected_t, reserved2) == 20, "pos_rejected_t has no implicit padding");

enum {
    POS_CATEGORY_ORDER_MAX = 9999,
    POS_STAND_BYTES = 52,
    POS_CATEGORY_GONE_PER_PUT = 6,
    POS_CATEGORY_GONE_PER_PULL = 8
};

static const uint32_t POS_GROUP_LOCAL = 0x80000000u;

enum {
    POS_PUT_CATEGORY = POS_REQUEST_CHANGE + 1,
    POS_PUT_CATEGORY_NAME,
    POS_CATEGORIES_COMPLETE,
    POS_CATEGORY_DONE,
    POS_CATEGORY_REFUSED,
    POS_REQUEST_CATEGORY_ADD,
    POS_REQUEST_CATEGORY_CHANGE,
    POS_REQUEST_CATEGORY_DISCARD,
    POS_CATEGORY_SET = POS_REJECTED + 1,
    POS_CATEGORY_GONE,
    POS_CATEGORY_CHANGE_SET,
    POS_CATEGORY_APPLIED,
    POS_CATEGORY_FAILED,
    POS_CATEGORY_DROPPED
};

enum {
    POS_CATEGORY_FLAG_LISTED = 1,
    POS_CATEGORY_FLAG_GONE = 2,
    POS_CATEGORY_FLAG_EXTRAS = 4,
    POS_CATEGORY_FLAG_STAND_CUT = 8,
    POS_CATEGORY_FLAG_LOCAL = 16
};

enum { POS_CATEGORY_FIELD_NAME = 1, POS_CATEGORY_FIELD_ORDER = 2, POS_CATEGORY_FIELDS_ALL = 3 };

enum {
    POS_REJECT_CATEGORY_LOCKED = 18,
    POS_REJECT_CATEGORY_NAME_CUT = 19,
    POS_REJECT_CATEGORY_GONE = 20,
    POS_REJECT_BAD_ORDER = 21,
    POS_REJECT_CATEGORY_IN_USE = 22,
    POS_REJECT_NOT_DISCARDABLE = 23
};

typedef struct {
    uint32_t group;
    uint32_t prev_group;
    int32_t order;
    uint32_t stand;
    uint8_t flags;
    uint8_t reserved[3];
    char stand_name[POS_STAND_BYTES];
} pos_put_category_t;

typedef struct {
    uint32_t last_group;
    uint32_t count;
} pos_categories_complete_t;

typedef struct {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint32_t reserved;
} pos_category_done_t;

typedef struct {
    uint16_t order;
    uint8_t mask;
    uint8_t reserved;
    char name[POS_NAME_BYTES];
} pos_request_category_add_t;

typedef struct {
    uint32_t group;
    uint16_t order;
    uint8_t mask;
    uint8_t reserved;
    char name[POS_NAME_BYTES];
} pos_request_category_change_t;

typedef struct {
    uint32_t group;
    int32_t order;
    uint32_t stand;
    uint8_t flags;
    uint8_t reserved[3];
    char stand_name[POS_STAND_BYTES];
} pos_category_set_t;

typedef struct {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint16_t order;
    uint8_t kind;
    uint8_t mask;
    char name[POS_NAME_BYTES];
} pos_category_change_set_t;

typedef struct {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint32_t pos_group;
    uint8_t outcome;
    uint8_t reserved[7];
} pos_category_applied_t;

_Static_assert(POS_PUT_CATEGORY == 0x0708, "category commands follow the product commands");
_Static_assert(POS_REQUEST_CATEGORY_DISCARD == 0x070F, "sixteen commands stay below the facts");
_Static_assert(POS_CATEGORY_SET == 0x074B, "category facts follow the product facts");
_Static_assert(POS_CATEGORY_DROPPED == 0x0750, "six category facts");
_Static_assert(sizeof(pos_put_category_t) == 72, "POS_PUT_CATEGORY payload is 72 bytes");
_Static_assert(offsetof(pos_put_category_t, flags) == 16, "pos_put_category_t has no implicit padding");
_Static_assert(offsetof(pos_put_category_t, stand_name) == 20, "pos_put_category_t has no implicit padding");
_Static_assert(sizeof(pos_categories_complete_t) == 8, "POS_CATEGORIES_COMPLETE payload is 8 bytes");
_Static_assert(sizeof(pos_category_done_t) == 16, "POS_CATEGORY_DONE payload is 16 bytes");
_Static_assert(offsetof(pos_category_done_t, group) == 8, "pos_category_done_t has no implicit padding");
_Static_assert(sizeof(pos_request_category_add_t) == 60, "POS_REQUEST_CATEGORY_ADD payload is 60 bytes");
_Static_assert(offsetof(pos_request_category_add_t, name) == 4, "pos_request_category_add_t has no implicit padding");
_Static_assert(sizeof(pos_request_category_change_t) == 64, "POS_REQUEST_CATEGORY_CHANGE payload is 64 bytes");
_Static_assert(offsetof(pos_request_category_change_t, mask) == 6,
               "pos_request_category_change_t has no implicit padding");
_Static_assert(offsetof(pos_request_category_change_t, name) == 8,
               "pos_request_category_change_t has no implicit padding");
_Static_assert(sizeof(pos_category_set_t) == 68, "POS_CATEGORY_SET payload is 68 bytes");
_Static_assert(offsetof(pos_category_set_t, flags) == 12, "pos_category_set_t has no implicit padding");
_Static_assert(offsetof(pos_category_set_t, stand_name) == 16, "pos_category_set_t has no implicit padding");
_Static_assert(sizeof(pos_category_change_set_t) == 72, "POS_CATEGORY_CHANGE_SET payload is 72 bytes");
_Static_assert(offsetof(pos_category_change_set_t, order) == 12, "pos_category_change_set_t has no implicit padding");
_Static_assert(offsetof(pos_category_change_set_t, name) == 16, "pos_category_change_set_t has no implicit padding");
_Static_assert(sizeof(pos_category_applied_t) == 24, "POS_CATEGORY_APPLIED payload is 24 bytes");
_Static_assert(offsetof(pos_category_applied_t, outcome) == 16, "pos_category_applied_t has no implicit padding");

typedef struct {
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
} pos_category_t;

typedef struct {
    pos_category_t entries[POS_GROUPS_CAP];
    uint32_t next_key;
    uint32_t next_change;
    uint32_t n_changes;
    uint32_t reserved;
} pos_categories_t;

_Static_assert(sizeof(pos_category_t) == 200, "a category entry is 200 bytes");
_Static_assert(offsetof(pos_category_t, want_order) == 20, "pos_category_t has no implicit padding");
_Static_assert(offsetof(pos_category_t, stand_name) == 28, "pos_category_t has no implicit padding");
_Static_assert(offsetof(pos_category_t, want_name) == 80, "pos_category_t has no implicit padding");
_Static_assert(offsetof(pos_category_t, reason) == 136, "pos_category_t has no implicit padding");
_Static_assert(sizeof(pos_categories_t) == 12816, "the category part of the catalog is 12816 bytes");
_Static_assert(offsetof(pos_categories_t, next_key) == 12800, "pos_categories_t has no implicit padding");

typedef struct {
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
} pos_item_t;

typedef struct {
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
} pos_change_t;

typedef struct {
    pos_item_t items[POS_ITEMS_CAP];
    pos_group_t groups[POS_GROUPS_CAP];
    pos_change_t changes[POS_CHANGES_CAP];
    uint32_t next_key;
    uint32_t next_change;
    uint32_t n_items;
    uint32_t n_groups;
    uint32_t n_changes;
    uint32_t n_rejected;
    uint32_t n_unapplied;
    uint32_t reserved;
    pos_categories_t categories;
} pos_slice_t;

_Static_assert(sizeof(pos_item_t) == 120, "an item entry is 120 bytes");
_Static_assert(offsetof(pos_item_t, inv) == 44, "pos_item_t has no implicit padding");
_Static_assert(offsetof(pos_item_t, name) == 64, "pos_item_t has no implicit padding");
_Static_assert(sizeof(pos_change_t) == 152, "a change entry is 152 bytes");
_Static_assert(offsetof(pos_change_t, name) == 32, "pos_change_t has no implicit padding");
_Static_assert(offsetof(pos_change_t, reason) == 88, "pos_change_t has no implicit padding");
_Static_assert(offsetof(pos_slice_t, groups) == 61440, "pos_slice_t has no implicit padding");
_Static_assert(offsetof(pos_slice_t, changes) == 65536, "pos_slice_t has no implicit padding");
_Static_assert(offsetof(pos_slice_t, next_key) == 104448, "pos_slice_t has no implicit padding");
_Static_assert(offsetof(pos_slice_t, categories) == 104480, "the category part follows the product part");
_Static_assert(sizeof(pos_slice_t) == 117296, "the catalog slice is 117296 bytes");

typedef struct {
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
} pos_view_t;

typedef struct {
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
} pos_change_info_t;

typedef struct {
    uint32_t group;
    uint32_t on_sale;
    uint32_t retired;
    uint32_t tax_group;
    uint32_t unit;
    uint8_t flags;
    core_str_t name;
} pos_group_info_t;

typedef struct {
    uint32_t group;
    bool include_retired;
    core_str_t search;
} pos_query_t;

typedef struct {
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
} pos_category_info_t;

typedef struct {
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
} pos_category_push_t;

extern const ev_type_t pos_types[];
extern const size_t pos_n_types;

const ev_type_t *pos_type(uint16_t id);

void pos_fold(void *slice, const ev_t *event);
void pos_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

extern const club_module_t catalog_module;

bool pos_menu_read(const pos_slice_t *catalog);
uint32_t pos_key_of_pos_id(const pos_slice_t *catalog, uint32_t pos_id);
bool pos_view(const pos_slice_t *catalog, uint32_t key, pos_view_t *out);
size_t pos_list(const pos_slice_t *catalog, const pos_query_t *query, uint32_t *keys, size_t cap);

core_str_t pos_group_name(const pos_slice_t *catalog, uint32_t group);
uint32_t pos_group_by_name(const pos_slice_t *catalog, core_str_t name);
bool pos_group_info(const pos_slice_t *catalog, uint32_t group, pos_group_info_t *out);
size_t pos_group_list(const pos_slice_t *catalog, uint32_t *groups, size_t cap);

bool pos_change_of(const pos_slice_t *catalog, uint32_t key, pos_change_info_t *out);
bool pos_change_get(const pos_slice_t *catalog, uint32_t change, pos_change_info_t *out);
uint32_t pos_next_waiting(const pos_slice_t *catalog, uint32_t after);
size_t pos_changes(const pos_slice_t *catalog, uint32_t *changes, size_t cap);
void pos_change_counts(const pos_slice_t *catalog, uint32_t *waiting, uint32_t *failed);

bool pos_group_is_local(uint32_t group);
bool pos_category(const pos_slice_t *catalog, uint32_t group, pos_category_info_t *out);
uint32_t pos_category_of_key(const pos_slice_t *catalog, uint32_t key);
bool pos_category_push(const pos_slice_t *catalog, uint32_t change, pos_category_push_t *out);
uint32_t pos_category_next_waiting(const pos_slice_t *catalog, uint32_t after);
void pos_category_change_counts(const pos_slice_t *catalog, uint32_t *waiting, uint32_t *failed);
#endif
