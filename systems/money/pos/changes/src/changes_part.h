#ifndef SYSTEMS_MONEY_POS_CHANGES_SRC_CHANGES_PART_H
#define SYSTEMS_MONEY_POS_CHANGES_SRC_CHANGES_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum {
    CHANGES_MISSING = 0x40000000,
    CHANGES_ACCEPTED = 0,
    CHANGES_CATEGORY_KEY_MAX = 0x7FFFFFFF,
    CHANGES_PUT_CATEGORY_FLAGS = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT,
    CHANGES_GONE_PER_PUT = 6,
    CHANGES_GONE_PER_PULL = 8,
    CHANGES_PRODUCTS_BYTES = sizeof(pos_answered_products),
    CHANGES_CATEGORIES_BYTES = sizeof(pos_answered_categories)
};

typedef struct changes_reply {
    const items_menu *menu;
    const call_request *call;
    uint16_t command;
    ev_out *out;
} changes_reply;

typedef struct changes_answer {
    uint8_t outcome;
    uint8_t reason;
    uint32_t key;
    uint32_t other;
    uint32_t group;
    uint32_t tax_group;
    uint32_t unit;
} changes_answer;

typedef struct changes_wanted {
    uint32_t key;
    uint8_t sale;
    uint8_t n_groups;
    uint32_t groups[POS_ITEM_GROUPS];
    core_str_t name;
} changes_wanted;

uint32_t changes_item_at(const items_menu *menu, uint32_t key);
uint32_t changes_item_at_pos_id(const items_menu *menu, uint32_t pos_id);
uint32_t changes_change_at(const items_menu *menu, uint32_t change);
uint32_t changes_change_at_key(const items_menu *menu, uint32_t key);
uint32_t changes_group_at(const items_menu *menu, uint32_t group);
uint32_t changes_category_at_change(const items_menu *menu, uint32_t change);
uint32_t changes_first_key(const items_menu *menu);
uint32_t changes_first_change(const items_menu *menu);
uint32_t changes_first_category_key(const items_menu *menu);
uint32_t changes_first_category_change(const items_menu *menu);
bool changes_item_has_group(const items_item *item, uint32_t group);
bool changes_entry_is(const items_category_entry *entry, unsigned flag);
bool changes_category_gone(const items_menu *menu, uint32_t group);
uint32_t changes_item_key_naming(const items_menu *menu, uint32_t group);

bool changes_item_room(const items_menu *menu, uint32_t *evict);
bool changes_change_room(const items_menu *menu);
uint32_t changes_evictable_group(const items_menu *menu);
uint32_t changes_default_source(const items_menu *menu, uint32_t group);
bool changes_tax_group_in_use(const items_menu *menu, uint32_t tax_group);
bool changes_unit_in_use(const items_menu *menu, uint32_t unit);
bool changes_inv_taken(const items_menu *menu, const char *inv);
uint32_t changes_free_key(const items_menu *menu);

bool changes_all_zero(const void *bytes, size_t count);
core_str_t changes_text(const char *text, size_t bytes);
bool changes_request_name_ok(const char *name);
void changes_club_inv(uint32_t key, char *inv);
bool changes_inv_equal(const char *left, const char *right);
bool changes_price_ok(int32_t price_cents);
bool changes_group_known(const items_menu *menu, uint32_t group);

uint32_t changes_clash(const items_menu *menu, const changes_wanted *wanted);
uint32_t changes_category_clash(const items_menu *menu, core_str_t name, uint32_t except_slot);
core_str_t changes_category_name_at(const items_menu *menu, uint32_t slot);
bool changes_category_order_at(const items_menu *menu, uint32_t slot, int32_t *order);

bool changes_emit_change_set(ev_out *out, const pos_change_set *event);
bool changes_emit_change_named(ev_out *out, const pos_change_named *event);
bool changes_emit_item_dropped(ev_out *out, const pos_key *event);
bool changes_emit_group_dropped(ev_out *out, const pos_group_id *event);
bool changes_emit_category_change_set(ev_out *out, const pos_category_change_set *event);
bool changes_emit_category_dropped(ev_out *out, const pos_group_id *event);
bool changes_emit_category_failed(ev_out *out, const pos_failure *event);
bool changes_emit_change_failed(ev_out *out, const pos_failure *event);
bool changes_emit_change_applied(ev_out *out, const pos_change_applied *event);
bool changes_emit_category_applied(ev_out *out, const pos_category_applied *event);
bool changes_emit_category_gone(ev_out *out, const pos_group_id *event);
bool changes_emit_category_set(ev_out *out, const pos_category_set *event);
bool changes_emit_group_set(ev_out *out, const pos_group *event);
bool changes_emit_rejected(ev_out *out, const pos_rejected *event);
unsigned char *changes_emit_answered_products(ev_out *out, const pos_answered_products *event, uint32_t tail_bytes);
unsigned char *changes_emit_answered_categories(ev_out *out, const pos_answered_categories *event, uint32_t tail_bytes);
const items_menu *changes_read_menu(const ev_view *view);

pos_rejected changes_refusal(const changes_reply *reply, uint8_t reason);
void changes_refuse(const changes_reply *reply, const pos_rejected *rejected);
void changes_refused(const changes_reply *reply, const pos_rejected *rejected, changes_answer *answer);
void changes_answer_products(const changes_reply *reply, const changes_answer *answer);
void changes_answer_categories(const changes_reply *reply, const changes_answer *answer);
void changes_answer_broken(const call_request *call, bool products, ev_out *out);

void changes_put_change_set(const changes_reply *reply, const pos_change_set *event);
void changes_put_change_named(const changes_reply *reply, const pos_change_named *event);
void changes_put_item_dropped(const changes_reply *reply, uint32_t key);
void changes_put_group_dropped(const changes_reply *reply, uint32_t group);
void changes_put_category_change_set(const changes_reply *reply, const pos_category_change_set *event);
void changes_put_category_dropped(const changes_reply *reply, uint32_t group);
extern const char changes_reason_unknown_value[POS_REASON_BYTES];

void changes_put_category_failure(const changes_reply *reply, const pos_failure *event);
void changes_put_category_failed(const changes_reply *reply, uint32_t change, uint32_t rev, const char *reason);
void changes_put_change_failed(const changes_reply *reply, const pos_failure *event);
void changes_put_change_applied(const changes_reply *reply, const pos_change_applied *event);
void changes_put_category_applied(const changes_reply *reply, const pos_category_applied *event);
void changes_put_category_gone(const changes_reply *reply, uint32_t group);
void changes_put_category_set(const changes_reply *reply, const pos_category_set *event);
void changes_put_group_set(const changes_reply *reply, const pos_group *event);

void changes_request_add(const changes_reply *reply, const pos_request_add *add);
void changes_request_change(const changes_reply *reply, const pos_request_change *request);
void changes_request_category_add(const changes_reply *reply, const pos_request_category_add *add);
void changes_request_category_change(const changes_reply *reply, const pos_request_category_change *request);
void changes_request_category_discard(const changes_reply *reply, const pos_request_category_discard *discard);
void changes_change_done(const changes_reply *reply, const pos_change_done *done);
void changes_change_refused(const changes_reply *reply, const pos_failure *refused);
void changes_category_done(const changes_reply *reply, const pos_category_done *done);
void changes_category_refused(const changes_reply *reply, const pos_failure *refused);
void changes_name_category(const changes_reply *reply, const pos_group *put);
void changes_list_category(const changes_reply *reply, const pos_put_category *put);
void changes_categories_complete(const changes_reply *reply, const pos_categories_complete *done);

#endif
