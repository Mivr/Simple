#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_SRC_OUTSIDE_MONEY_GLUE_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_SRC_OUTSIDE_MONEY_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/shared/outside_money/outside_money.h"

void outside_money_money_on_pos_group_set(outside_money_money *state, const ev_head *head, const pos_group *event);
void outside_money_money_on_pos_group_dropped(outside_money_money *state, const ev_head *head, const pos_group_id *event);
void outside_money_money_on_pos_change_set(outside_money_money *state, const ev_head *head, const pos_change_set *event);
void outside_money_money_on_pos_change_named(outside_money_money *state, const ev_head *head, const pos_change_named *event);
void outside_money_money_on_pos_change_applied(outside_money_money *state, const ev_head *head, const pos_change_applied *event);
void outside_money_money_on_pos_change_failed(outside_money_money *state, const ev_head *head, const pos_failure *event);
void outside_money_money_on_pos_category_set(outside_money_money *state, const ev_head *head, const pos_category_set *event);
void outside_money_money_on_pos_category_gone(outside_money_money *state, const ev_head *head, const pos_group_id *event);
void outside_money_money_on_pos_category_change_set(outside_money_money *state, const ev_head *head, const pos_category_change_set *event);
void outside_money_money_on_pos_category_applied(outside_money_money *state, const ev_head *head, const pos_category_applied *event);
void outside_money_money_on_pos_category_failed(outside_money_money *state, const ev_head *head, const pos_failure *event);
void outside_money_money_on_pos_category_dropped(outside_money_money *state, const ev_head *head, const pos_group_id *event);
void outside_money_money_on_sales_receipt_set(outside_money_money *state, const ev_head *head, const money_sales_receipt *event);
void outside_money_money_on_sales_taken_up_to(outside_money_money *state, const ev_head *head, const money_sales_mark *event);
void outside_money_money_on_cardpay_sale_set(outside_money_money *state, const ev_head *head, const bank_cardpay_sale *event);
void outside_money_money_on_cardpay_taken_up_to(outside_money_money *state, const ev_head *head, const bank_cardpay_mark *event);
void outside_money_money_on_wallet_balance_set(outside_money_money *state, const ev_head *head, const bank_wallet_balance *event);
void outside_money_money_on_wallet_txn_set(outside_money_money *state, const ev_head *head, const bank_wallet_txn *event);
void outside_money_money_on_pos_item_set(outside_money_money *state, const ev_head *head, const pos_item_set *event);
void outside_money_money_on_pos_item_gone(outside_money_money *state, const ev_head *head, const pos_key *event);
void outside_money_money_on_pos_item_dropped(outside_money_money *state, const ev_head *head, const pos_key *event);

#endif
