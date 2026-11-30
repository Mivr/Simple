#ifndef CATALOG_SRC_INTERNAL_H
#define CATALOG_SRC_INTERNAL_H

#include "systems/club/pos/catalog/catalog.h"

enum {
    POS_MISSING = 0x40000000,
    POS_ACCEPTED = 0,
    POS_FIELD_UNCOVERED = 16,
    POS_PUT_ITEM_FLAGS = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT
};

typedef struct {
    const pos_slice_t *catalog;
    const ev_t *command;
    rx_emit_t *out;
} pos_reply_t;

typedef int (*pos_order_t)(const pos_slice_t *catalog, uint32_t left, uint32_t right);

extern const ev_type_t pos_category_type_rows[];
extern const size_t pos_category_n_type_rows;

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

void pos_react_put_item(const pos_reply_t *reply);
void pos_react_put_name(const pos_reply_t *reply);
void pos_react_put_group(const pos_reply_t *reply);
void pos_react_pull_complete(const pos_reply_t *reply);
void pos_react_change_done(const pos_reply_t *reply);
void pos_react_change_refused(const pos_reply_t *reply);
void pos_react_request_add(const pos_reply_t *reply);
void pos_react_request_change(const pos_reply_t *reply);
#endif
