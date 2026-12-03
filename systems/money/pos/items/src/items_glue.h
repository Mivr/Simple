#ifndef SYSTEMS_MONEY_POS_ITEMS_SRC_ITEMS_GLUE_H
#define SYSTEMS_MONEY_POS_ITEMS_SRC_ITEMS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/items/src/items_part.h"

const items_menu *items_read_menu(const ev_view *view);
bool items_emit_item_set(ev_out *out, const pos_item_set *event);
bool items_emit_item_named(ev_out *out, const pos_item_named *event);
bool items_emit_item_gone(ev_out *out, const pos_key *event);
bool items_emit_item_dropped(ev_out *out, const pos_key *event);
bool items_emit_group_set(ev_out *out, const pos_group *event);
bool items_emit_group_dropped(ev_out *out, const pos_group_id *event);
bool items_emit_change_applied(ev_out *out, const pos_change_applied *event);
bool items_emit_category_applied(ev_out *out, const pos_category_applied *event);
bool items_emit_rejected(ev_out *out, const pos_rejected *event);

void items_on_put_item(const ev_view *view, const ev_head *head, const pos_put_item *event, ev_out *out);
void items_on_put_item_name(const ev_view *view, const ev_head *head, const pos_put_name *event, ev_out *out);
void items_on_put_group(const ev_view *view, const ev_head *head, const pos_group *event, ev_out *out);
void items_on_pull_complete(const ev_view *view, const ev_head *head, const pos_pull_complete *event, ev_out *out);

void items_menu_on_item_set(items_menu *state, const ev_head *head, const pos_item_set *event);
void items_menu_on_item_named(items_menu *state, const ev_head *head, const pos_item_named *event);
void items_menu_on_item_gone(items_menu *state, const ev_head *head, const pos_key *event);
void items_menu_on_item_dropped(items_menu *state, const ev_head *head, const pos_key *event);
void items_menu_on_group_set(items_menu *state, const ev_head *head, const pos_group *event);
void items_menu_on_group_dropped(items_menu *state, const ev_head *head, const pos_group_id *event);
void items_menu_on_change_set(items_menu *state, const ev_head *head, const pos_change_set *event);
void items_menu_on_change_named(items_menu *state, const ev_head *head, const pos_change_named *event);
void items_menu_on_change_applied(items_menu *state, const ev_head *head, const pos_change_applied *event);
void items_menu_on_change_failed(items_menu *state, const ev_head *head, const pos_failure *event);
void items_menu_on_rejected(items_menu *state, const ev_head *head, const pos_rejected *event);
void items_menu_on_category_set(items_menu *state, const ev_head *head, const pos_category_set *event);
void items_menu_on_category_gone(items_menu *state, const ev_head *head, const pos_group_id *event);
void items_menu_on_category_change_set(items_menu *state, const ev_head *head, const pos_category_change_set *event);
void items_menu_on_category_applied(items_menu *state, const ev_head *head, const pos_category_applied *event);
void items_menu_on_category_failed(items_menu *state, const ev_head *head, const pos_failure *event);
void items_menu_on_category_dropped(items_menu *state, const ev_head *head, const pos_group_id *event);

void items_menu_count_unapplied(items_menu *state);
void items_free_change_of(items_menu *menu, uint32_t key);
items_item *items_held_item(items_menu *menu, uint32_t key);
void items_name_known(const items_reply *reply, const pos_put_name *put, const items_item *item);
void items_pull_complete(const items_reply *reply, const pos_pull_complete *done);

#endif
