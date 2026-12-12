#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_SRC_ICASH_PARSE_MENU_GLUE_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_SRC_ICASH_PARSE_MENU_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/icash_parse_menu/icash_parse_menu.h"

const icash_parse_menu_menu *icash_parse_menu_read_menu(const ev_view *view);

bool icash_parse_menu_emit_put_group(ev_out *out, const pos_group *event);
bool icash_parse_menu_emit_put_item(ev_out *out, const pos_put_item *event);
bool icash_parse_menu_emit_put_item_name(ev_out *out, const pos_put_name *event);
bool icash_parse_menu_emit_pull_complete(ev_out *out, const pos_pull_complete *event);
bool icash_parse_menu_emit_put_category_name(ev_out *out, const pos_group *event);
bool icash_parse_menu_emit_put_category(ev_out *out, const pos_put_category *event);
bool icash_parse_menu_emit_categories_complete(ev_out *out, const pos_categories_complete *event);
bool icash_parse_menu_emit_parse_next(ev_out *out, const icash_parse_next *event);
bool icash_parse_menu_emit_parse_slice(ev_out *out, const icash_parse_slice *event);
bool icash_parse_menu_emit_result(ev_out *out, const outcall_result *event);
bool icash_parse_menu_emit_refusal_text(ev_out *out, const icash_refusal_text *event);
bool icash_parse_menu_emit_pull_again(ev_out *out, const icash_pull_again *event);

void icash_parse_menu_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void icash_parse_menu_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_parse_menu_on_parse_slice(const ev_view *view, const ev_head *head, const icash_parse_slice *event, ev_out *out);
void icash_parse_menu_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

void icash_parse_menu_menu_on_go(icash_parse_menu_menu *state, const ev_head *head, const outcall_go *event);
void icash_parse_menu_menu_on_parse_next(icash_parse_menu_menu *state, const ev_head *head, const icash_parse_next *event);
void icash_parse_menu_menu_on_result(icash_parse_menu_menu *state, const ev_head *head, const outcall_result *event);
void icash_parse_menu_menu_on_pull_again(icash_parse_menu_menu *state, const ev_head *head, const icash_pull_again *event);
void icash_parse_menu_menu_on_put_group(icash_parse_menu_menu *state, const ev_head *head, const pos_group *event);
void icash_parse_menu_menu_on_put_item(icash_parse_menu_menu *state, const ev_head *head, const pos_put_item *event);
void icash_parse_menu_menu_on_put_item_name(icash_parse_menu_menu *state, const ev_head *head, const pos_put_name *event);
void icash_parse_menu_menu_on_pull_complete(icash_parse_menu_menu *state, const ev_head *head, const pos_pull_complete *event);
void icash_parse_menu_menu_on_put_category_name(icash_parse_menu_menu *state, const ev_head *head, const pos_group *event);
void icash_parse_menu_menu_on_put_category(icash_parse_menu_menu *state, const ev_head *head, const pos_put_category *event);
void icash_parse_menu_menu_on_categories_complete(icash_parse_menu_menu *state, const ev_head *head, const pos_categories_complete *event);
void icash_parse_menu_menu_on_rt_started(icash_parse_menu_menu *state, const ev_head *head, const ev_started *event);
void icash_parse_menu_menu_on_tick(icash_parse_menu_menu *state, const ev_head *head, const clock_tick *event);
void icash_parse_menu_menu_on_wake(icash_parse_menu_menu *state, const ev_head *head, const clock_wake *event);

#endif
