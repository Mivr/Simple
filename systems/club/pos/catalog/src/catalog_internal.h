#ifndef CATALOG_SRC_INTERNAL_H
#define CATALOG_SRC_INTERNAL_H

#include "systems/club/pos/catalog/catalog.h"

enum {
    POS_MISSING = 0x40000000,
    POS_ACCEPTED = 0,
    POS_FIELD_UNCOVERED = 16,
    POS_PUT_ITEM_FLAGS = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT,
    POS_PUT_CATEGORY_FLAGS = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT,
    POS_CATEGORY_KEY_MAX = 0x7FFFFFFF
};

typedef struct {
    const pos_slice_t *catalog;
    const ev_t *command;
    rx_emit_t *out;
} pos_reply_t;

typedef int (*pos_order_t)(const pos_slice_t *catalog, uint32_t left, uint32_t right);

uint32_t pos_item_at(const pos_slice_t *catalog, uint32_t key);
uint32_t pos_item_at_pos_id(const pos_slice_t *catalog, uint32_t pos_id);
uint32_t pos_change_at(const pos_slice_t *catalog, uint32_t change);
uint32_t pos_change_at_key(const pos_slice_t *catalog, uint32_t key);
uint32_t pos_group_at(const pos_slice_t *catalog, uint32_t group);
bool pos_price_ok(int32_t price_cents);
bool pos_group_known(const pos_slice_t *catalog, uint32_t group);
uint32_t pos_first_key(const pos_slice_t *catalog);
uint32_t pos_first_change(const pos_slice_t *catalog);
bool pos_item_room(const pos_slice_t *catalog, uint32_t *evict);
bool pos_change_room(const pos_slice_t *catalog);
uint32_t pos_evictable_group(const pos_slice_t *catalog);
uint32_t pos_default_source(const pos_slice_t *catalog, uint32_t group);
bool pos_tax_group_in_use(const pos_slice_t *catalog, uint32_t tax_group);
bool pos_unit_in_use(const pos_slice_t *catalog, uint32_t unit);
bool pos_item_has_group(const pos_item_t *item, uint32_t group);
bool pos_waiting_covers(const pos_slice_t *catalog, uint32_t key, unsigned field);

bool pos_all_zero(const void *bytes, size_t count);
bool pos_text_ok(const char *text, size_t bytes);
bool pos_request_name_ok(const char *name);
core_str_t pos_text(const char *text, size_t bytes);
core_str_t pos_empty_text(void);
void pos_fold_case(char *text, size_t bytes);
bool pos_fold_equal(core_str_t left, core_str_t right);
bool pos_fold_contains(core_str_t hay, core_str_t needle);
bool pos_inv_equal(const char *left, const char *right);
void pos_club_inv(uint32_t key, char *inv);
int pos_text_order(core_str_t left, core_str_t right);

void pos_view_of(const pos_item_t *item, const pos_change_t *change, pos_view_t *out);
void pos_view_at(const pos_slice_t *catalog, uint32_t slot, pos_view_t *out);
bool pos_view_has_group(const pos_view_t *view, uint32_t group);
uint32_t pos_clash(const pos_slice_t *catalog, const pos_view_t *wanted);
size_t pos_insert_sorted(const pos_slice_t *catalog, pos_order_t order, uint32_t *slots, size_t count, size_t cap,
                         uint32_t slot);

void pos_emit(const pos_reply_t *reply, uint16_t type, const void *payload, size_t bytes);
pos_rejected_t pos_refusal(const pos_reply_t *reply, uint8_t reason);
void pos_refuse(const pos_reply_t *reply, const pos_rejected_t *rejected);
void pos_emit_dropped(const pos_reply_t *reply, uint32_t key);
void pos_emit_group_dropped(const pos_reply_t *reply, uint32_t group);
void pos_emit_category_failed(const pos_reply_t *reply, uint32_t change, uint32_t rev, const char *reason);

const pos_category_t *pos_entry(const pos_slice_t *catalog, uint32_t slot);
bool pos_entry_is(const pos_category_t *entry, unsigned flag);
core_str_t pos_category_name_at(const pos_slice_t *catalog, uint32_t slot);
uint8_t pos_category_name_flags_at(const pos_slice_t *catalog, uint32_t slot);
int32_t pos_category_order_at(const pos_slice_t *catalog, uint32_t slot, bool *known);
uint32_t pos_category_at_change(const pos_slice_t *catalog, uint32_t change);
uint32_t pos_category_clash(const pos_slice_t *catalog, core_str_t name, uint32_t except_slot);
bool pos_category_gone(const pos_slice_t *catalog, uint32_t group);
bool pos_category_pushable(const pos_slice_t *catalog, uint32_t slot);
uint32_t pos_item_key_naming(const pos_slice_t *catalog, uint32_t group);

void pos_react_put_item(const pos_reply_t *reply);
void pos_react_put_name(const pos_reply_t *reply);
void pos_react_put_group(const pos_reply_t *reply);
void pos_react_pull_complete(const pos_reply_t *reply);
void pos_react_change_done(const pos_reply_t *reply);
void pos_react_change_refused(const pos_reply_t *reply);
void pos_react_request_add(const pos_reply_t *reply);
void pos_react_request_change(const pos_reply_t *reply);
void pos_react_put_category_name(const pos_reply_t *reply);
void pos_react_put_category(const pos_reply_t *reply);
void pos_react_categories_complete(const pos_reply_t *reply);
void pos_react_category_done(const pos_reply_t *reply);
void pos_react_category_refused(const pos_reply_t *reply);
void pos_react_request_category_add(const pos_reply_t *reply);
void pos_react_request_category_change(const pos_reply_t *reply);
void pos_react_request_category_discard(const pos_reply_t *reply);

void pos_category_entry_freed(pos_slice_t *catalog, uint32_t slot);
void pos_fold_category_set(pos_slice_t *catalog, const ev_t *event);
void pos_fold_category_gone(pos_slice_t *catalog, const ev_t *event);
void pos_fold_category_change_set(pos_slice_t *catalog, const ev_t *event);
void pos_fold_category_applied(pos_slice_t *catalog, const ev_t *event);
void pos_fold_category_failed(pos_slice_t *catalog, const ev_t *event);
void pos_fold_category_dropped(pos_slice_t *catalog, const ev_t *event);
#endif
